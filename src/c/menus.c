#include "windows.h"
#include "comm.h"
#include "amounts.h"
#include "ui.h"

// --- Shared ---

static ActionMenuLevel *s_root;

static void prv_did_close(ActionMenu *menu, const ActionMenuItem *performed, void *context) {
  action_menu_hierarchy_destroy(action_menu_get_root_level(menu), NULL, NULL);
  s_root = NULL;
}

static void prv_open(ActionMenuLevel *root) {
  ActionMenuConfig config = {
    .root_level = root,
    .colors = {
      .background = PBL_IF_COLOR_ELSE(ACCENT_COLOR, GColorWhite),
      .foreground = GColorBlack,
    },
    .align = ActionMenuAlignCenter,
    .did_close = prv_did_close,
  };
  action_menu_open(&config);
}

// --- Add menu ---

enum { ADD_VOICE, ADD_SUGGESTED, ADD_RECENT, ADD_LISTS, ADD_REFRESH };

static void prv_add_action(ActionMenu *menu, const ActionMenuItem *item, void *context) {
  switch ((int)action_menu_item_get_action_data(item)) {
    case ADD_VOICE:
      voice_start(list_window_get());
      break;
    case ADD_SUGGESTED:
      pick_window_push(KIND_SUGGESTED);
      break;
    case ADD_RECENT:
      pick_window_push(KIND_RECENT);
      break;
    case ADD_LISTS:
      pick_window_push(KIND_LISTS);
      break;
    case ADD_REFRESH:
      comm_refresh();
      ui_toast(list_window_get(), "Refreshing…");
      break;
  }
}

void menu_open_add(void) {
  s_root = action_menu_level_create(5);
  action_menu_level_add_action(s_root, "Voice", prv_add_action, (void *)ADD_VOICE);
  action_menu_level_add_action(s_root, "Suggestions", prv_add_action, (void *)ADD_SUGGESTED);
  action_menu_level_add_action(s_root, "Recent", prv_add_action, (void *)ADD_RECENT);
  action_menu_level_add_action(s_root, "Switch list", prv_add_action, (void *)ADD_LISTS);
  action_menu_level_add_action(s_root, "Refresh", prv_add_action, (void *)ADD_REFRESH);
  prv_open(s_root);
}

// --- Item menu: done + amounts ---

#define ACTION_DONE -1
#define ACTION_CLEAR -2

static int32_t s_item_id;
static Amount s_amounts[MAX_AMOUNTS];
static Entry s_pick;  // copy of the picker entry being added with an amount

static Entry *prv_find_item(int32_t id) {
  for (int i = 0; i < g_list.count; i++) {
    if (g_list.items[i].id == id) {
      return &g_list.items[i];
    }
  }
  return NULL;
}

static void prv_item_action(ActionMenu *menu, const ActionMenuItem *action, void *context) {
  int which = (int)action_menu_item_get_action_data(action);
  Entry *e = prv_find_item(s_item_id);
  if (!e) {
    return;
  }
  if (which == ACTION_DONE) {
    list_window_toggle_tick(e->id);
    return;
  }
  const char *desc = (which == ACTION_CLEAR) ? "" : s_amounts[which].value;
  utf8_copy(e->desc, desc, sizeof(e->desc));
  comm_set_desc(e->id, e->desc);
  list_window_update();
}

void menu_open_item(int32_t item_id) {
  Entry *e = prv_find_item(item_id);
  if (!e) {
    return;
  }
  s_item_id = item_id;
  int n = amounts_suggest(e->desc, s_amounts);
  s_root = action_menu_level_create(n + 2);
  action_menu_level_add_action(s_root, e->ticked ? "Not done" : "Done", prv_item_action, (void *)ACTION_DONE);
  for (int i = 0; i < n; i++) {
    action_menu_level_add_action(s_root, s_amounts[i].label, prv_item_action, (void *)i);
  }
  if (e->desc[0]) {
    action_menu_level_add_action(s_root, "Clear amount", prv_item_action, (void *)ACTION_CLEAR);
  }
  prv_open(s_root);
}

// --- Picker: add with an amount ---

static void prv_pick_action(ActionMenu *menu, const ActionMenuItem *action, void *context) {
  int which = (int)action_menu_item_get_action_data(action);
  const char *desc = (which == ACTION_DONE) ? "" : s_amounts[which].value;
  comm_add(s_pick.name, desc, false);
  // Mark the row in the picker as added
  for (int i = 0; i < g_picks.count; i++) {
    if (strcmp(g_picks.entries[i].name, s_pick.name) == 0) {
      g_picks.entries[i].added = true;
      utf8_copy(g_picks.entries[i].desc, desc, sizeof(g_picks.entries[i].desc));
    }
  }
  vibes_short_pulse();
  pick_window_redraw();
}

void menu_open_pick_amount(const Entry *entry) {
  s_pick = *entry;
  int n = amounts_suggest("", s_amounts);
  s_root = action_menu_level_create(n + 1);
  action_menu_level_add_action(s_root, "Add", prv_pick_action, (void *)ACTION_DONE);
  for (int i = 0; i < n; i++) {
    action_menu_level_add_action(s_root, s_amounts[i].value, prv_pick_action, (void *)i);
  }
  prv_open(s_root);
}

// --- Voice ---

static DictationSession *s_dictation;
static Window *s_voice_window;

static void prv_dictation_done(DictationSession *session, DictationSessionStatus status,
                               char *transcription, void *context) {
  if (status != DictationSessionStatusSuccess || !transcription || !transcription[0]) {
    return;  // the system already showed an error
  }
  comm_add(transcription, "", true);
  char text[MESSAGE_LEN];
  snprintf(text, sizeof(text), "Adding %s", transcription);
  ui_toast(s_voice_window ? s_voice_window : top_window(), text);
}

void voice_start(Window *toast_window) {
  s_voice_window = toast_window;
  if (!s_dictation) {
    s_dictation = dictation_session_create(256, prv_dictation_done, NULL);
    if (s_dictation) {
      dictation_session_enable_confirmation(s_dictation, true);
    }
  }
  if (!s_dictation || dictation_session_start(s_dictation) != DictationSessionStatusSuccess) {
    vibes_double_pulse();
    ui_toast(toast_window, comm_phone_ready() ? "Voice input is not available" : "Phone not connected");
  }
}

void voice_deinit(void) {
  if (s_dictation) {
    dictation_session_destroy(s_dictation);
    s_dictation = NULL;
  }
}
