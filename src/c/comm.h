#pragma once
#include "app.h"

typedef struct {
  void (*list_changed)(void);              // g_list was replaced or its status changed
  void (*picks_changed)(void);             // g_picks was filled
  void (*icons_changed)(void);             // new icons arrived
  void (*info)(const char *message);       // short message for a toast
  void (*send_failed)(void);               // the phone could not be reached
  void (*scales)(uint8_t text, uint8_t icon); // text and icon size from the settings
} CommHandlers;

void comm_init(CommHandlers handlers);
void comm_deinit(void);
bool comm_phone_ready(void);

void comm_refresh(void);
void comm_add(const char *name, const char *desc, bool voice);
void comm_tick(int32_t item_id);
void comm_set_desc(int32_t item_id, const char *desc);
void comm_get_picks(Kind kind);
void comm_select_list(int32_t list_id);
