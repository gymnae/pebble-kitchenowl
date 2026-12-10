#include "cache.h"

#define CACHE_VERSION 1
#define KEY_HEADER 1
#define KEY_PENDING 2
#define KEY_ITEMS 10
#define CACHE_MAX_ITEMS 48
#define PER_KEY 4
#define MAX_PENDING 16

typedef struct {
  uint8_t version;
  uint8_t count;
  char list_name[LIST_NAME_LEN];
} CacheHeader;

typedef struct {
  int32_t id;
  uint16_t icon;
  char name[34];
  char desc[16];
} CachedItem;  // 56 bytes, 4 per key (persist values are at most 256 bytes)

typedef struct {
  uint8_t count;
  int32_t ids[MAX_PENDING];
} PendingTicks;

void cache_load_list(void) {
  CacheHeader header;
  if (persist_read_data(KEY_HEADER, &header, sizeof(header)) != sizeof(header) ||
      header.version != CACHE_VERSION) {
    return;
  }
  CachedItem chunk[PER_KEY];
  int count = 0;
  for (int k = 0; count < header.count && k < CACHE_MAX_ITEMS / PER_KEY; k++) {
    if (persist_read_data(KEY_ITEMS + k, chunk, sizeof(chunk)) <= 0) {
      break;
    }
    for (int i = 0; i < PER_KEY && count < header.count; i++, count++) {
      Entry *e = &g_list.items[count];
      memset(e, 0, sizeof(*e));
      e->id = chunk[i].id;
      e->icon = chunk[i].icon;
      utf8_copy(e->name, chunk[i].name, sizeof(e->name));
      utf8_copy(e->desc, chunk[i].desc, sizeof(e->desc));
    }
  }
  g_list.count = count;
  utf8_copy(g_list.list_name, header.list_name, sizeof(g_list.list_name));
  g_list.from_cache = true;
}

void cache_save_list(void) {
  CacheHeader header = {.version = CACHE_VERSION};
  int count = 0;
  for (int i = 0; i < g_list.count && count < CACHE_MAX_ITEMS; i++) {
    if (!g_list.items[i].ticked) {
      count++;
    }
  }
  header.count = count;
  utf8_copy(header.list_name, g_list.list_name, sizeof(header.list_name));
  persist_write_data(KEY_HEADER, &header, sizeof(header));

  CachedItem chunk[PER_KEY];
  int written = 0;
  int key = 0;
  for (int i = 0; i < g_list.count && written < count; i++) {
    const Entry *e = &g_list.items[i];
    if (e->ticked) {
      continue;
    }
    CachedItem *c = &chunk[written % PER_KEY];
    memset(c, 0, sizeof(*c));
    c->id = e->id;
    c->icon = e->icon;
    utf8_copy(c->name, e->name, sizeof(c->name));
    utf8_copy(c->desc, e->desc, sizeof(c->desc));
    written++;
    if (written % PER_KEY == 0 || written == count) {
      persist_write_data(KEY_ITEMS + key++, chunk, sizeof(chunk));
    }
  }
  // Remove chunks of a previously longer list
  for (; key < CACHE_MAX_ITEMS / PER_KEY; key++) {
    if (persist_exists(KEY_ITEMS + key)) {
      persist_delete(KEY_ITEMS + key);
    }
  }
}

void cache_save_pending_ticks(void) {
  PendingTicks pending = {0};
  for (int i = 0; i < g_list.count && pending.count < MAX_PENDING; i++) {
    if (g_list.items[i].ticked) {
      pending.ids[pending.count++] = g_list.items[i].id;
    }
  }
  if (pending.count) {
    persist_write_data(KEY_PENDING, &pending, sizeof(pending));
  } else if (persist_exists(KEY_PENDING)) {
    persist_delete(KEY_PENDING);
  }
}

int cache_take_pending_ticks(int32_t *ids, int max) {
  PendingTicks pending;
  if (persist_read_data(KEY_PENDING, &pending, sizeof(pending)) != sizeof(pending)) {
    return 0;
  }
  persist_delete(KEY_PENDING);
  int n = pending.count < max ? pending.count : max;
  memcpy(ids, pending.ids, n * sizeof(int32_t));
  return n;
}
