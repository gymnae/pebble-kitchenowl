#include "ui.h"
#include "icons.h"

#define PAD 5
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#define KEY_SCALES 40
// Gap between a row's content and the edge of a round screen
#define ROUND_MARGIN 6

typedef struct {
  const char *title;        // title font
  const char *title_small;  // title of rows that are not selected on round screens
  const char *sub;          // second line
  int16_t title_h, title_small_h, sub_h;  // line heights
} TextStyle;

static const TextStyle s_styles[] = {
  {FONT_KEY_GOTHIC_18_BOLD, FONT_KEY_GOTHIC_14_BOLD, FONT_KEY_GOTHIC_14, 22, 18, 16},
  {FONT_KEY_GOTHIC_24_BOLD, FONT_KEY_GOTHIC_18_BOLD, FONT_KEY_GOTHIC_18, 28, 22, 20},
  {FONT_KEY_GOTHIC_28_BOLD, FONT_KEY_GOTHIC_24_BOLD, FONT_KEY_GOTHIC_24, 34, 28, 28},
};

// Icon edges per icon size; the larger screens get larger icons. The phone renders these sizes.
#if PBL_DISPLAY_WIDTH >= 200
static const uint8_t s_icon_sizes[] = {24, 28, 36};
#else
static const uint8_t s_icon_sizes[] = {20, 24, 32};
#endif

static struct {
  uint8_t text;
  uint8_t icon;
} s_scales = {SCALE_MEDIUM, SCALE_MEDIUM};

void ui_init(void) {
  if (persist_read_data(KEY_SCALES, &s_scales, sizeof(s_scales)) != sizeof(s_scales) ||
      s_scales.text > SCALE_LARGE || s_scales.icon > SCALE_LARGE) {
    s_scales.text = SCALE_MEDIUM;
    s_scales.icon = SCALE_MEDIUM;
  }
}

bool ui_set_scales(uint8_t text_scale, uint8_t icon_scale) {
  if (text_scale > SCALE_LARGE || icon_scale > SCALE_LARGE ||
      (text_scale == s_scales.text && icon_scale == s_scales.icon)) {
    return false;
  }
  s_scales.text = text_scale;
  s_scales.icon = icon_scale;
  persist_write_data(KEY_SCALES, &s_scales, sizeof(s_scales));
  return true;
}

uint8_t ui_icon_size(void) {
  return s_icon_sizes[s_scales.icon];
}

static const TextStyle *prv_style(void) {
  return &s_styles[s_scales.text];
}

GFont ui_title_font(void) {
  return fonts_get_system_font(prv_style()->title);
}

GFont ui_sub_font(void) {
  return fonts_get_system_font(prv_style()->sub);
}

int16_t ui_title_height(void) {
  return prv_style()->title_h;
}

static int16_t prv_slot_w(void) {
  return ui_icon_size() + 4;
}

int16_t ui_row_height(bool has_subtitle, bool selected) {
  const TextStyle *st = prv_style();
  const int16_t icon = ui_icon_size();
#if defined(PBL_ROUND)
  if (!selected) {
    return MAX(st->title_small_h + 16, icon + 10);
  }
  int16_t h = MAX(st->title_h + 24, icon + 20);
  return has_subtitle ? h + st->sub_h - 10 : h;
#else
  int16_t h = MAX(st->title_h + 10, icon + 10);
  return has_subtitle ? h + st->sub_h - 10 : h;
#endif
}

static GColor prv_fg(const Layer *cell) {
  return menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack;
}

#if defined(PBL_ROUND)
static int16_t prv_isqrt(int32_t n) {
  int32_t x = n, y = (x + 1) / 2;
  while (y < x) {
    x = y;
    y = (x + n / x) / 2;
  }
  return (int16_t)x;
}

// How far the edge of the round screen reaches into the cell between rows top and bottom (cell
// coordinates): the inset that keeps content inside the circle on both sides.
static int16_t prv_round_inset(const Layer *cell, int16_t top, int16_t bottom) {
  const GRect screen = layer_convert_rect_to_screen(cell, GRect(0, top, 1, bottom - top));
  const int32_t r = PBL_DISPLAY_WIDTH / 2;
  const int32_t cy = PBL_DISPLAY_HEIGHT / 2;
  const int32_t dy = MAX(abs(screen.origin.y - cy), abs(screen.origin.y + screen.size.h - cy));
  if (dy >= r) {
    return r;
  }
  return r - prv_isqrt(r * r - dy * dy);
}
#endif

static void prv_draw_box(GContext *ctx, GRect slot, GColor fg) {
  const int s = ui_icon_size() * 14 / 24;
  GRect box = GRect(slot.origin.x + (slot.size.w - s) / 2, slot.origin.y + (slot.size.h - s) / 2, s, s);
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_round_rect(ctx, box, 2);
}

static void prv_draw_check(GContext *ctx, GRect slot, GColor fg) {
  const GPoint c = grect_center_point(&slot);
  const int u = ui_icon_size() * 7 / 24;  // half the width of the mark
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_line(ctx, GPoint(c.x - u, c.y), GPoint(c.x - u * 2 / 7, c.y + u * 5 / 7));
  graphics_draw_line(ctx, GPoint(c.x - u * 2 / 7, c.y + u * 5 / 7), GPoint(c.x + u, c.y - u * 5 / 7));
  graphics_context_set_stroke_width(ctx, 1);
}

static void prv_draw_symbol(GContext *ctx, GRect slot, char symbol, GColor fg) {
  const GPoint c = grect_center_point(&slot);
  const int u = ui_icon_size() * 7 / 24;
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 3);
  if (symbol == '+') {
    graphics_draw_line(ctx, GPoint(c.x - u, c.y), GPoint(c.x + u, c.y));
    graphics_draw_line(ctx, GPoint(c.x, c.y - u), GPoint(c.x, c.y + u));
  } else {
    // three lines: "list"
    for (int i = -1; i <= 1; i++) {
      graphics_draw_line(ctx, GPoint(c.x - u, c.y + i * u * 5 / 7), GPoint(c.x + u, c.y + i * u * 5 / 7));
    }
  }
  graphics_context_set_stroke_width(ctx, 1);
}

typedef struct {
  char symbol;       // '+' or 'l' for actions, 0 for items
  uint16_t icon;
  SlotMode mode;
  bool ticked;
} Slot;

// Icon slot, title and an optional second line. On round screens the row follows the curve of
// the screen: it starts where the screen edge allows at the row's height, as in the system menus.
static void prv_draw_row(GContext *ctx, const Layer *cell, const Slot *slot, const char *title,
                         const char *subtitle) {
  const GRect bounds = layer_get_bounds(cell);
  const GColor fg = prv_fg(cell);
  const TextStyle *st = prv_style();
  const int16_t icon = ui_icon_size();
  const int16_t slot_w = prv_slot_w();
  const bool has_sub = subtitle && subtitle[0];

#if defined(PBL_ROUND)
  const bool selected = menu_cell_layer_is_highlighted(cell);
  GFont title_font = fonts_get_system_font(selected ? st->title : st->title_small);
  const int16_t title_h = selected ? st->title_h : st->title_small_h;
  const bool show_sub = has_sub && selected;
#else
  GFont title_font = fonts_get_system_font(st->title);
  const int16_t title_h = st->title_h;
  const bool show_sub = has_sub;
#endif
  GFont sub_font = fonts_get_system_font(st->sub);

  // Gothic leaves space above the letters, so the block sits a little higher than centred
  const int16_t lift = title_h / 8;
  const int16_t block_h = show_sub ? title_h + st->sub_h - 4 : title_h;
  const int16_t y = (bounds.size.h - block_h) / 2 - lift;
  const int16_t sub_y = y + title_h - 4;
  const GRect slot_rect_v = GRect(0, (bounds.size.h - icon) / 2, slot_w, icon);

#if defined(PBL_ROUND)
  // Left edge from the widest part of the block (title, subtitle and icon together)
  const int16_t block_top = MIN(y + lift, slot_rect_v.origin.y);
  const int16_t block_bottom = MAX(show_sub ? sub_y + st->sub_h : y + title_h, slot_rect_v.origin.y + icon);
  const int16_t x0 = prv_round_inset(cell, block_top, block_bottom) + ROUND_MARGIN;
  const int16_t title_right =
      bounds.size.w - prv_round_inset(cell, y + lift, y + title_h) - ROUND_MARGIN;
  const int16_t sub_right =
      bounds.size.w - prv_round_inset(cell, sub_y, sub_y + st->sub_h) - ROUND_MARGIN;
#else
  const int16_t x0 = PAD;
  const int16_t title_right = bounds.size.w - PAD;
  const int16_t sub_right = title_right;
#endif
  const int16_t text_x = x0 + slot_w + 3;

  GRect slot_rect = GRect(x0, slot_rect_v.origin.y, slot_w, icon);
  if (slot->symbol) {
    prv_draw_symbol(ctx, slot_rect, slot->symbol, fg);
  } else if (slot->ticked) {
    prv_draw_check(ctx, slot_rect, fg);
  } else if (icons_has(slot->icon)) {
    icons_draw(ctx, slot->icon, GPoint(slot_rect.origin.x + 2, slot_rect.origin.y), fg);
  } else if (slot->mode == SLOT_BOX) {
    prv_draw_box(ctx, slot_rect, fg);
  }

  graphics_context_set_text_color(ctx, fg);
  GRect title_rect = GRect(text_x, y, MAX(title_right - text_x, 0), title_h);
  graphics_draw_text(ctx, title, title_font, title_rect, GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft, NULL);
  if (slot->ticked) {
    GSize size = graphics_text_layout_get_content_size(title, title_font, title_rect,
                                                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
    graphics_context_set_stroke_color(ctx, fg);
    graphics_context_set_stroke_width(ctx, 2);
    const int16_t ly = y + title_h * 5 / 8;
    graphics_draw_line(ctx, GPoint(text_x, ly), GPoint(text_x + size.w, ly));
    graphics_context_set_stroke_width(ctx, 1);
  }
  if (show_sub) {
    GRect sub_rect = GRect(text_x, sub_y, MAX(sub_right - text_x, 0), st->sub_h);
    graphics_draw_text(ctx, subtitle, sub_font, sub_rect, GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentLeft, NULL);
  }
}

void ui_draw_entry(GContext *ctx, const Layer *cell, const char *title, const char *subtitle,
                   uint16_t icon, SlotMode slot_mode, bool ticked) {
  const Slot slot = {.icon = icon, .mode = slot_mode, .ticked = ticked};
  prv_draw_row(ctx, cell, &slot, title, subtitle);
}

void ui_draw_action(GContext *ctx, const Layer *cell, char symbol, const char *title,
                    const char *subtitle) {
  const Slot slot = {.symbol = symbol};
  prv_draw_row(ctx, cell, &slot, title, subtitle);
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
