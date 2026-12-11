#pragma once
#include "app.h"

// KitchenOwl item icons, rendered by the phone from the icon font of the user's own KitchenOwl
// server and sent as 1-bit bitmaps. Kept in memory for this session only.

// data: [size] then repeated [code point low, code point high, rows of ceil(size/8) bytes, MSB first]
bool icons_add(const uint8_t *data, uint16_t length);
bool icons_has(uint16_t code_point);
void icons_draw(GContext *ctx, uint16_t code_point, GPoint origin, GColor color);
// Drops all icons, e.g. when the icon size changes
void icons_deinit(void);
