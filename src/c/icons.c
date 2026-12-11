#include "icons.h"
#include "ui.h"

#define MAX_ICONS 64

typedef struct {
  uint16_t code_point;
  GBitmap *bitmap;
} IconSlot;

static IconSlot s_icons[MAX_ICONS];
static int s_count;
static int s_next_evict;
static GColor s_palette[2];

static IconSlot *prv_find(uint16_t code_point) {
  for (int i = 0; i < s_count; i++) {
    if (s_icons[i].code_point == code_point) {
      return &s_icons[i];
    }
  }
  return NULL;
}

bool icons_has(uint16_t code_point) {
  return code_point && prv_find(code_point);
}

bool icons_add(const uint8_t *data, uint16_t length) {
  if (length < 1) {
    return false;
  }
  const uint8_t size = data[0];
  if (size != ui_icon_size()) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Ignoring icons of size %d", size);
    return false;
  }
  const int src_stride = (size + 7) / 8;
  const int record = 2 + src_stride * size;
  bool added = false;
  for (int at = 1; at + record <= length; at += record) {
    uint16_t cp = data[at] | (data[at + 1] << 8);
    IconSlot *slot = prv_find(cp);
    if (!slot) {
      if (s_count < MAX_ICONS) {
        slot = &s_icons[s_count++];
      } else {
        slot = &s_icons[s_next_evict];
        s_next_evict = (s_next_evict + 1) % MAX_ICONS;
        gbitmap_destroy(slot->bitmap);
      }
      slot->code_point = cp;
      slot->bitmap = gbitmap_create_blank(GSize(size, size), GBitmapFormat1BitPalette);
      if (!slot->bitmap) {
        APP_LOG(APP_LOG_LEVEL_ERROR, "Out of memory for icons");
        s_count--;
        return added;
      }
      gbitmap_set_palette(slot->bitmap, s_palette, false);
    }
    uint8_t *dst = gbitmap_get_data(slot->bitmap);
    const int dst_stride = gbitmap_get_bytes_per_row(slot->bitmap);
    for (int y = 0; y < size; y++) {
      memcpy(dst + y * dst_stride, data + at + 2 + y * src_stride, src_stride);
    }
    added = true;
  }
  return added;
}

void icons_draw(GContext *ctx, uint16_t code_point, GPoint origin, GColor color) {
  IconSlot *slot = code_point ? prv_find(code_point) : NULL;
  if (!slot) {
    return;
  }
  // All icons share one palette, set right before drawing
  s_palette[0] = GColorClear;
  s_palette[1] = color;
  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  GSize size = gbitmap_get_bounds(slot->bitmap).size;
  graphics_draw_bitmap_in_rect(ctx, slot->bitmap, GRect(origin.x, origin.y, size.w, size.h));
  graphics_context_set_compositing_mode(ctx, GCompOpAssign);
}

void icons_deinit(void) {
  for (int i = 0; i < s_count; i++) {
    gbitmap_destroy(s_icons[i].bitmap);
  }
  s_count = 0;
  s_next_evict = 0;
}
