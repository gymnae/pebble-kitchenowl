#pragma once
#include <pebble.h>

// Sizes are bytes of UTF-8. The phone truncates at character boundaries.
#define MAX_ITEMS 80
#define MAX_PICKS 40
#define NAME_LEN 40
#define DESC_LEN 24
#define LIST_NAME_LEN 32
#define MESSAGE_LEN 64

// Icon edge in pixels. The larger screens of Pebble Time 2 and Round 2 get larger icons.
#if PBL_DISPLAY_WIDTH >= 200
#define ICON_SIZE 28
#else
#define ICON_SIZE 24
#endif

#define ACCENT_COLOR PBL_IF_COLOR_ELSE(GColorJaegerGreen, GColorBlack)

typedef struct {
  int32_t id;          // KitchenOwl item id (or list id for KIND_LISTS)
  uint16_t icon;       // code point in KitchenOwl's icon font, 0 = none
  bool ticked;         // ticked off on the watch, not yet sent
  bool added;          // pickers: added during this visit
  char name[NAME_LEN];
  char desc[DESC_LEN]; // amount / description (household name for KIND_LISTS)
} Entry;

typedef enum {
  KIND_ITEMS = 0,
  KIND_SUGGESTED = 1,
  KIND_RECENT = 2,
  KIND_LISTS = 3,
} Kind;

typedef enum {
  CMD_REFRESH = 1,     // IconSize
  CMD_ADD = 2,         // ItemName, ItemDesc
  CMD_TICK = 3,        // ItemId
  CMD_SET_DESC = 4,    // ItemId, ItemDesc
  CMD_GET_PICKS = 5,   // Kind
  CMD_SELECT_LIST = 6, // ItemId (list id)
} Command;

typedef enum {
  STATUS_OK = 0,
  STATUS_NOT_CONFIGURED = 1,
  STATUS_ERROR = 2,
  STATUS_NO_LIST = 3,
  STATUS_LOADING = 4,
  STATUS_INFO = 5,     // transient message, shown as a toast
} Status;

typedef struct {
  Entry items[MAX_ITEMS];
  int count;
  Status status;
  char message[MESSAGE_LEN];
  char list_name[LIST_NAME_LEN];
  bool from_cache;     // showing the copy saved on the watch, not yet synced
} ListModel;

typedef struct {
  Entry entries[MAX_PICKS];
  int count;
  Kind kind;
  bool loading;
} PickModel;

extern ListModel g_list;
extern PickModel g_picks;

// Copies at most size-1 bytes without cutting a UTF-8 character in half.
void utf8_copy(char *dst, const char *src, size_t size);
