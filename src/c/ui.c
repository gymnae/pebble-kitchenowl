#include "ui.h"
#include "icons.h"

#define PAD 5
#define SLOT (ICON_SIZE + 4)

int16_t ui_row_height(bool has_subtitle, bool selected) {
#if defined(PBL_ROUND)
  return selected ? (has_subtitle ? 62 : 52) : 38;
#else
  return has_subtitle ? 48 : 38;
#endif
}

static GColor prv_fg(const Layer *cell) {
  return menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack;
}

static void prv_draw_box(GContext *ctx, GRect slot, GColor fg, bool ticked) {
  const int s = 14;
  GRect box = GRect(slot.origin.x + (slot.size.w - s) / 2, slot.origin.y + (slot.size.h - s) / 2, s, s);
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 1);
  if (!ticked) {
    graphics_draw_round_rect(ctx, box, 2);
  }
}

static void prv_draw_check(GContext *ctx, GRect slot, GColor fg) {
  const GPoint c = grect_center_point(&slot);
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_line(ctx, GPoint(c.x - 7, c.y), GPoint(c.x - 2, c.y + 5));
  graphics_draw_line(ctx, GPoint(c.x - 2, c.y + 5), GPoint(c.x + 7, c.y - 5));
  graphics_context_set_stroke_width(ctx, 1);
}

void ui_draw_entry(GContext *ctx, const Layer *cell, const char *title, const char *subtitle,
                   uint16_t icon, SlotMode slot_mode, bool ticked) {
  const GRect bounds = layer_get_bounds(cell);
  const GColor fg = prv_fg(cell);
  const bool has_sub = subtitle && subtitle[0];
  const bool has_icon = icons_has(icon);
  const bool has_slot = true;
  GFont title_font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont sub_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);

  int16_t slot_w = has_slot ? SLOT : 0;
  int16_t text_x = PAD + slot_w + (has_slot ? 3 : 0);
  int16_t text_w = bounds.size.w - text_x - PAD;
  GTextAlignment align = GTextAlignmentLeft;

#if defined(PBL_ROUND)
  // Centre the whole row (slot + text) on round screens, where the corners are cut off
  const bool selected = menu_cell_layer_is_highlighted(cell);
  if (!selected) {
    title_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  }
  const int16_t max_w = bounds.size.w - 2 * 18 - slot_w;
  GSize title_size = graphics_text_layout_get_content_size(
      title, title_font, GRect(0, 0, max_w, 30), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int16_t block_w = slot_w + (has_slot ? 3 : 0) + title_size.w;
  int16_t x0 = (bounds.size.w - block_w) / 2;
  text_x = x0 + slot_w + (has_slot ? 3 : 0);
  text_w = title_size.w + 2;
  const bool show_sub = has_sub && selected;
#else
  int16_t x0 = PAD;
  const bool show_sub = has_sub;
#endif

  const int16_t title_h = 28;
  const int16_t sub_h = 20;
  const int16_t block_h = show_sub ? title_h + sub_h - 4 : title_h;
  int16_t y = (bounds.size.h - block_h) / 2 - 3;

  if (has_slot) {
    GRect slot = GRect(x0, (bounds.size.h - ICON_SIZE) / 2, slot_w, ICON_SIZE);
    if (ticked) {
      prv_draw_check(ctx, slot, fg);
    } else if (has_icon) {
      icons_draw(ctx, icon, GPoint(slot.origin.x + 2, slot.origin.y), fg);
    } else if (slot_mode == SLOT_BOX) {
      prv_draw_box(ctx, slot, fg, false);
    }
  }

  graphics_context_set_text_color(ctx, fg);
  GRect title_rect = GRect(text_x, y, text_w, title_h);
  graphics_draw_text(ctx, title, title_font, title_rect, GTextOverflowModeTrailingEllipsis, align, NULL);
  if (ticked) {
    GSize size = graphics_text_layout_get_content_size(title, title_font, title_rect,
                                                       GTextOverflowModeTrailingEllipsis, align);
    graphics_context_set_stroke_color(ctx, fg);
    graphics_context_set_stroke_width(ctx, 2);
    int16_t ly = y + 17;
    graphics_draw_line(ctx, GPoint(text_x, ly), GPoint(text_x + size.w, ly));
    graphics_context_set_stroke_width(ctx, 1);
  }
  if (show_sub) {
#if defined(PBL_ROUND)
    GRect sub_rect = GRect(18, y + title_h - 4, bounds.size.w - 36, sub_h);
    GTextAlignment sub_align = GTextAlignmentCenter;
#else
    GRect sub_rect = GRect(text_x, y + title_h - 4, text_w, sub_h);
    GTextAlignment sub_align = GTextAlignmentLeft;
#endif
    graphics_draw_text(ctx, subtitle, sub_font, sub_rect, GTextOverflowModeTrailingEllipsis, sub_align, NULL);
  }
}

static void prv_draw_symbol(GContext *ctx, GRect slot, char symbol, GColor fg) {
  const GPoint c = grect_center_point(&slot);
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 3);
  if (symbol == '+') {
    graphics_draw_line(ctx, GPoint(c.x - 7, c.y), GPoint(c.x + 7, c.y));
    graphics_draw_line(ctx, GPoint(c.x, c.y - 7), GPoint(c.x, c.y + 7));
  } else {
    // three lines: "list"
    for (int i = -1; i <= 1; i++) {
      graphics_draw_line(ctx, GPoint(c.x - 7, c.y + i * 5), GPoint(c.x + 7, c.y + i * 5));
    }
  }
  graphics_context_set_stroke_width(ctx, 1);
}

void ui_draw_action(GContext *ctx, const Layer *cell, char symbol, const char *title,
                    const char *subtitle) {
  const GRect bounds = layer_get_bounds(cell);
  const GColor fg = prv_fg(cell);
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont sub_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  const bool has_sub = subtitle && subtitle[0];
#if defined(PBL_ROUND)
  GSize size = graphics_text_layout_get_content_size(title, font, GRect(0, 0, bounds.size.w - 60, 30),
                                                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int16_t x0 = (bounds.size.w - (SLOT + 3 + size.w)) / 2;
  const bool show_sub = has_sub && menu_cell_layer_is_highlighted(cell);
#else
  int16_t x0 = PAD;
  const bool show_sub = has_sub;
#endif
  int16_t text_x = x0 + SLOT + 3;
  const int16_t block_h = show_sub ? 44 : 28;
  int16_t y = (bounds.size.h - block_h) / 2 - 3;
  prv_draw_symbol(ctx, GRect(x0, (bounds.size.h - ICON_SIZE) / 2, SLOT, ICON_SIZE), symbol, fg);
  graphics_context_set_text_color(ctx, fg);
  graphics_draw_text(ctx, title, font, GRect(text_x, y, bounds.size.w - text_x - PAD, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  if (show_sub) {
#if defined(PBL_ROUND)
    GRect sub_rect = GRect(18, y + 24, bounds.size.w - 36, 20);
    GTextAlignment sub_align = GTextAlignmentCenter;
#else
    GRect sub_rect = GRect(text_x, y + 24, bounds.size.w - text_x - PAD, 20);
    GTextAlignment sub_align = GTextAlignmentLeft;
#endif
    graphics_draw_text(ctx, subtitle, sub_font, sub_rect, GTextOverflowModeTrailingEllipsis, sub_align, NULL);
  }
}

// --- Toast ---

static Layer *s_toast_layer;
static AppTimer *s_toast_timer;
static char s_toast_text[MESSAGE_LEN];

static GRect prv_toast_frame(Layer *root) {
  GRect area = layer_get_unobstructed_bounds(root);
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  const int16_t w = area.size.w - PBL_IF_ROUND_ELSE(60, 16);
  GSize text = graphics_text_layout_get_content_size(s_toast_text, font, GRect(0, 0, w - 12, 60),
                                                     GTextOverflowModeWordWrap, GTextAlignmentCenter);
  const int16_t h = text.h + 12;
  const int16_t bottom = area.origin.y + area.size.h - PBL_IF_ROUND_ELSE(28, 8);
  return GRect((area.size.w - w) / 2, bottom - h, w, h);
}

static void prv_toast_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  graphics_fill_rect(ctx, b, 6, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_draw_round_rect(ctx, grect_inset(b, GEdgeInsets(1)), 5);
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, s_toast_text, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(6, 2, b.size.w - 12, b.size.h - 4), GTextOverflowModeWordWrap,
                     GTextAlignmentCenter, NULL);
}

static void prv_toast_hide(void *data) {
  s_toast_timer = NULL;
  if (s_toast_layer) {
    layer_set_hidden(s_toast_layer, true);
  }
}

void ui_toast(Window *window, const char *text) {
  if (!window) {
    return;
  }
  Layer *root = window_get_root_layer(window);
  if (!s_toast_layer) {
    s_toast_layer = layer_create(GRect(0, 0, 10, 10));
    layer_set_update_proc(s_toast_layer, prv_toast_update);
  }
  utf8_copy(s_toast_text, text, sizeof(s_toast_text));
  layer_remove_from_parent(s_toast_layer);
  layer_add_child(root, s_toast_layer);
  layer_set_frame(s_toast_layer, prv_toast_frame(root));
  layer_set_hidden(s_toast_layer, false);
  layer_mark_dirty(s_toast_layer);
  if (s_toast_timer) {
    app_timer_reschedule(s_toast_timer, 1800);
  } else {
    s_toast_timer = app_timer_register(1800, prv_toast_hide, NULL);
  }
}

void ui_toast_detach(void) {
  if (s_toast_layer) {
    layer_remove_from_parent(s_toast_layer);
    layer_set_hidden(s_toast_layer, true);
  }
}

void ui_toast_deinit(void) {
  if (s_toast_timer) {
    app_timer_cancel(s_toast_timer);
    s_toast_timer = NULL;
  }
  if (s_toast_layer) {
    layer_destroy(s_toast_layer);
    s_toast_layer = NULL;
  }
}

StatusBarLayer *ui_status_bar_create(Layer *root) {
  StatusBarLayer *bar = status_bar_layer_create();
#if defined(PBL_COLOR)
  status_bar_layer_set_colors(bar, ACCENT_COLOR, GColorWhite);
#else
  status_bar_layer_set_colors(bar, GColorWhite, GColorBlack);
  status_bar_layer_set_separator_mode(bar, StatusBarLayerSeparatorModeDotted);
#endif
  layer_add_child(root, status_bar_layer_get_layer(bar));
  return bar;
}
