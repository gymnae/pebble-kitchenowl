#pragma once
#include "app.h"

// Text and icon size, chosen in the settings page: 0 small, 1 medium, 2 large
#define SCALE_SMALL 0
#define SCALE_MEDIUM 1
#define SCALE_LARGE 2

// Loads the saved sizes. Call before any window is created.
void ui_init(void);
// Saves new sizes. Returns true when anything changed.
bool ui_set_scales(uint8_t text_scale, uint8_t icon_scale);
// Icon edge in pixels for the current icon size
uint8_t ui_icon_size(void);
GFont ui_title_font(void);
GFont ui_sub_font(void);
int16_t ui_title_height(void);

// Height of a list row with or without a second line, for the given selection state.
int16_t ui_row_height(bool has_subtitle, bool selected);

typedef enum {
  SLOT_BOX,      // icon, or an empty checkbox when the item has none (shopping list)
  SLOT_RESERVE,  // icon, or empty space so names line up (pickers)
} SlotMode;

// Draws an item row: icon, name and an optional subtitle. Ticked items show a check mark and a
// struck-through name.
void ui_draw_entry(GContext *ctx, const Layer *cell, const char *title, const char *subtitle,
                   uint16_t icon, SlotMode slot_mode, bool ticked);

// Draws a row with a symbol drawn in code ('+' add, 'l' list) instead of an icon.
void ui_draw_action(GContext *ctx, const Layer *cell, char symbol, const char *title,
                    const char *subtitle);

// Short, self-dismissing message at the bottom of the given window.
void ui_toast(Window *window, const char *text);
void ui_toast_deinit(void);
// Call from a window's unload handler before its layers go away.
void ui_toast_detach(void);

// Status bar in the app's colours.
StatusBarLayer *ui_status_bar_create(Layer *root);
