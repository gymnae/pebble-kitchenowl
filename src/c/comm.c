#include "comm.h"
#include "icons.h"
#include "ui.h"

// Watch -> phone messages are queued and sent one at a time. Phone -> watch lists arrive in
// chunks: Kind, Count (total entries), Index (first entry in this chunk) and Text, which holds
// records separated by 0x1E with fields separated by 0x1F: id, icon, name, description.

#define QUEUE_LEN 16
#define MAX_ATTEMPTS 4
#define RECORD_SEP '\x1e'
#define FIELD_SEP '\x1f'

typedef struct {
  uint8_t cmd;
  int8_t kind;
  int32_t id;
  char name[NAME_LEN * 3];
  char desc[DESC_LEN];
  bool voice;
} Outgoing;

static CommHandlers s_handlers;
static Outgoing s_queue[QUEUE_LEN];
static int s_queue_head, s_queue_len;
static bool s_sending;
static int s_attempts;
static AppTimer *s_retry_timer;
static bool s_phone_ready;

// Items are received into a staging copy so the visible list never shows half a transfer.
static Entry s_staging[MAX_ITEMS];
static int s_staging_count;

static void prv_send_next(void);

bool comm_phone_ready(void) {
  return s_phone_ready;
}

static void prv_retry(void *data) {
  s_retry_timer = NULL;
  prv_send_next();
}

static void prv_send_next(void) {
  if (s_sending || s_queue_len == 0 || !s_phone_ready || s_retry_timer) {
    return;
  }
  const Outgoing *out = &s_queue[s_queue_head];
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) {
    s_retry_timer = app_timer_register(250, prv_retry, NULL);
    return;
  }
  dict_write_uint8(iter, MESSAGE_KEY_Cmd, out->cmd);
  switch (out->cmd) {
    case CMD_REFRESH:
      dict_write_uint8(iter, MESSAGE_KEY_IconSize, ui_icon_size());
      break;
    case CMD_ADD:
      dict_write_cstring(iter, MESSAGE_KEY_ItemName, out->name);
      dict_write_cstring(iter, MESSAGE_KEY_ItemDesc, out->desc);
      if (out->voice) {
        dict_write_uint8(iter, MESSAGE_KEY_Voice, 1);
      }
      break;
    case CMD_SET_DESC:
      dict_write_int32(iter, MESSAGE_KEY_ItemId, out->id);
      dict_write_cstring(iter, MESSAGE_KEY_ItemDesc, out->desc);
      break;
    case CMD_TICK:
    case CMD_SELECT_LIST:
      dict_write_int32(iter, MESSAGE_KEY_ItemId, out->id);
      break;
    case CMD_GET_PICKS:
      dict_write_uint8(iter, MESSAGE_KEY_Kind, out->kind);
      break;
  }
  if (app_message_outbox_send() == APP_MSG_OK) {
    s_sending = true;
  } else {
    s_retry_timer = app_timer_register(250, prv_retry, NULL);
  }
}

static void prv_pop(void) {
  s_queue_head = (s_queue_head + 1) % QUEUE_LEN;
  s_queue_len--;
  s_attempts = 0;
}

static void prv_enqueue(const Outgoing *out) {
  if (s_queue_len == QUEUE_LEN) {
    // Drop the oldest refresh or picks request rather than an edit
    APP_LOG(APP_LOG_LEVEL_WARNING, "Outbox queue full, dropping oldest message");
    prv_pop();
  }
  s_queue[(s_queue_head + s_queue_len) % QUEUE_LEN] = *out;
  s_queue_len++;
  prv_send_next();
}

static void prv_outbox_sent(DictionaryIterator *iter, void *context) {
  s_sending = false;
  prv_pop();
  prv_send_next();
}

static void prv_outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  s_sending = false;
  APP_LOG(APP_LOG_LEVEL_WARNING, "Outbox failed: %d (attempt %d)", (int)reason, s_attempts + 1);
  if (++s_attempts >= MAX_ATTEMPTS) {
    prv_pop();
    if (s_handlers.send_failed) {
      s_handlers.send_failed();
    }
  }
  s_retry_timer = app_timer_register(400 * s_attempts + 200, prv_retry, NULL);
}

// Copies one field up to the next separator into dst and returns the position after it.
static const char *prv_field(const char *p, char *dst, size_t size) {
  const char *end = p;
  while (*end && *end != FIELD_SEP && *end != RECORD_SEP) {
    end++;
  }
  char tmp[NAME_LEN + 8];
  size_t len = end - p;
  if (len > sizeof(tmp) - 1) {
    len = sizeof(tmp) - 1;
  }
  memcpy(tmp, p, len);
  tmp[len] = '\0';
  utf8_copy(dst, tmp, size);
  return (*end == FIELD_SEP) ? end + 1 : end;
}

static int prv_parse_records(const char *text, Entry *entries, int index, int max) {
  const char *p = text;
  char num[12];
  while (*p && index < max) {
    Entry *e = &entries[index];
    memset(e, 0, sizeof(*e));
    p = prv_field(p, num, sizeof(num));
    e->id = atoi(num);
    p = prv_field(p, num, sizeof(num));
    e->icon = (uint16_t)atoi(num);
    p = prv_field(p, e->name, sizeof(e->name));
    p = prv_field(p, e->desc, sizeof(e->desc));
    while (*p && *p != RECORD_SEP) {
      p++;
    }
    if (*p == RECORD_SEP) {
      p++;
    }
    index++;
  }
  return index;
}

static void prv_commit_items(void) {
  // Keep the tick marks of items that are ticked on the watch but not sent yet
  for (int i = 0; i < s_staging_count; i++) {
    for (int j = 0; j < g_list.count; j++) {
      if (g_list.items[j].ticked && g_list.items[j].id == s_staging[i].id) {
        s_staging[i].ticked = true;
        break;
      }
    }
  }
  memcpy(g_list.items, s_staging, sizeof(Entry) * s_staging_count);
  g_list.count = s_staging_count;
  g_list.from_cache = false;
  g_list.status = STATUS_OK;
  if (s_handlers.list_changed) {
    s_handlers.list_changed();
  }
}

static void prv_handle_chunk(Kind kind, DictionaryIterator *iter) {
  Tuple *t_count = dict_find(iter, MESSAGE_KEY_Count);
  Tuple *t_index = dict_find(iter, MESSAGE_KEY_Index);
  Tuple *t_text = dict_find(iter, MESSAGE_KEY_Text);
  int count = t_count ? (int)t_count->value->int32 : 0;
  int index = t_index ? (int)t_index->value->int32 : 0;
  const char *text = t_text ? t_text->value->cstring : "";

  if (kind == KIND_ITEMS) {
    int filled = prv_parse_records(text, s_staging, index, MAX_ITEMS);
    s_staging_count = filled;
    if (count == 0 || filled >= count || filled >= MAX_ITEMS) {
      s_staging_count = (count < filled) ? count : filled;
      prv_commit_items();
    }
  } else {
    if (index == 0) {
      g_picks.kind = kind;
      g_picks.count = 0;
    }
    if (g_picks.kind != kind) {
      return;  // a stale answer for a picker that was closed
    }
    int filled = prv_parse_records(text, g_picks.entries, index, MAX_PICKS);
    g_picks.count = filled;
    if (count == 0 || filled >= count || filled >= MAX_PICKS) {
      g_picks.count = (count < filled) ? count : filled;
      g_picks.loading = false;
      if (s_handlers.picks_changed) {
        s_handlers.picks_changed();
      }
    }
  }
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  bool was_ready = s_phone_ready;
  s_phone_ready = true;

  Tuple *t_status = dict_find(iter, MESSAGE_KEY_Status);
  if (t_status) {
    Status status = (Status)t_status->value->int32;
    Tuple *t_text = dict_find(iter, MESSAGE_KEY_Text);
    Tuple *t_list = dict_find(iter, MESSAGE_KEY_ListName);
    if (t_list) {
      utf8_copy(g_list.list_name, t_list->value->cstring, sizeof(g_list.list_name));
    }
    if (status == STATUS_INFO) {
      if (t_text && s_handlers.info) {
        s_handlers.info(t_text->value->cstring);
      }
    } else {
      g_list.status = status;
      utf8_copy(g_list.message, t_text ? t_text->value->cstring : "", sizeof(g_list.message));
      if (status == STATUS_NOT_CONFIGURED || status == STATUS_NO_LIST) {
        g_list.count = 0;
        g_list.from_cache = false;
      }
      if (s_handlers.list_changed) {
        s_handlers.list_changed();
      }
    }
  }

  Tuple *t_kind = dict_find(iter, MESSAGE_KEY_Kind);
  if (t_kind) {
    prv_handle_chunk((Kind)t_kind->value->int32, iter);
  }

  // Text and icon size from the settings page
  Tuple *t_text_scale = dict_find(iter, MESSAGE_KEY_TextScale);
  Tuple *t_icon_scale = dict_find(iter, MESSAGE_KEY_IconScale);
  if (t_text_scale && t_icon_scale && s_handlers.scales) {
    s_handlers.scales((uint8_t)t_text_scale->value->int32, (uint8_t)t_icon_scale->value->int32);
  }

  Tuple *t_icons = dict_find(iter, MESSAGE_KEY_IconData);
  if (t_icons && t_icons->type == TUPLE_BYTE_ARRAY) {
    if (icons_add(t_icons->value->data, t_icons->length) && s_handlers.icons_changed) {
      s_handlers.icons_changed();
    }
  }

  if (!was_ready) {
    prv_send_next();
  }
}

static void prv_inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "Inbox dropped: %d", (int)reason);
}

void comm_init(CommHandlers handlers) {
  s_handlers = handlers;
  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_inbox_dropped(prv_inbox_dropped);
  app_message_register_outbox_sent(prv_outbox_sent);
  app_message_register_outbox_failed(prv_outbox_failed);
  uint32_t inbox = app_message_inbox_size_maximum();
  if (inbox > 2048) {
    inbox = 2048;
  }
  app_message_open(inbox, 256);
}

void comm_deinit(void) {
  if (s_retry_timer) {
    app_timer_cancel(s_retry_timer);
    s_retry_timer = NULL;
  }
  app_message_deregister_callbacks();
}

void comm_refresh(void) {
  // A refresh already waiting in the queue is enough
  for (int i = 0; i < s_queue_len; i++) {
    if (s_queue[(s_queue_head + i) % QUEUE_LEN].cmd == CMD_REFRESH && (i > 0 || !s_sending)) {
      return;
    }
  }
  Outgoing out = {.cmd = CMD_REFRESH};
  prv_enqueue(&out);
}

void comm_add(const char *name, const char *desc, bool voice) {
  Outgoing out = {.cmd = CMD_ADD, .voice = voice};
  utf8_copy(out.name, name, sizeof(out.name));
  utf8_copy(out.desc, desc ? desc : "", sizeof(out.desc));
  prv_enqueue(&out);
}

void comm_tick(int32_t item_id) {
  Outgoing out = {.cmd = CMD_TICK, .id = item_id};
  prv_enqueue(&out);
}

void comm_set_desc(int32_t item_id, const char *desc) {
  Outgoing out = {.cmd = CMD_SET_DESC, .id = item_id};
  utf8_copy(out.desc, desc ? desc : "", sizeof(out.desc));
  prv_enqueue(&out);
}

void comm_get_picks(Kind kind) {
  g_picks.kind = kind;
  g_picks.count = 0;
  g_picks.loading = true;
  Outgoing out = {.cmd = CMD_GET_PICKS, .kind = (int8_t)kind};
  prv_enqueue(&out);
}

void comm_select_list(int32_t list_id) {
  Outgoing out = {.cmd = CMD_SELECT_LIST, .id = list_id};
  prv_enqueue(&out);
}
