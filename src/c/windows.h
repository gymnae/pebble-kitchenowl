#pragma once
#include "app.h"

// Main window: the shopping list
void list_window_push(void);
void list_window_update(void);        // g_list changed
void list_window_redraw(void);        // icons arrived
void list_window_toggle_tick(int32_t item_id);
void list_window_commit_ticks(void);  // send ticks now (e.g. before closing)
Window *list_window_get(void);

// Picker for suggested / recent items and for shopping lists
void pick_window_push(Kind kind);
void pick_window_update(void);        // g_picks changed
void pick_window_redraw(void);
Window *pick_window_get(void);        // NULL when closed

// Action menus
void menu_open_add(void);
void menu_open_item(int32_t item_id);
void menu_open_pick_amount(const Entry *entry);

// Voice input; toast_window shows the result
void voice_start(Window *toast_window);
void voice_deinit(void);

// The window currently on top, for toasts
Window *top_window(void);
