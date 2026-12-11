#include "windows.h"
#include "comm.h"
#include "ui.h"

// Suggested items, recent items or shopping lists. Selecting a suggestion adds it and keeps the
// window open, so several items can be added in a row; holding select picks an amount first.

static Window *s_window;
static MenuLayer *s_menu;
static StatusBarLayer *s_status_bar;
static Kind s_kind;

Window *pick_window_get(void) {
  return s_window;
}

static const char *prv_title(void) {
  switch (s_kind) {
    case KIND_SUGGESTED: return "Suggestions";
    case KIND_RECENT: return "Recent";
    default: return "Shopping lists";
  }
}

static bool prv_has_entries(void) {
  return !g_picks.loading && g_picks.kind == s_kind && g_picks.count > 0;
}

static uint16_t prv_num_rows(MenuLayer *menu, uint16_t section, void *context) {
  return prv_has_entries() ? g_picks.count : 1;
}

static int16_t prv_header_height(MenuLayer *menu, uint16_t section, void *context) {
  return PBL_IF_ROUND_ELSE(0, MENU_CELL_BASIC_HEADER_HEIGHT);
}

static void prv_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  menu_cell_basic_header_draw(ctx, cell, prv_title());
}

static int16_t prv_cell_height(MenuLayer *menu, MenuIndex *index, void *context) {
  bool selected = menu_layer_is_index_selected(menu, index);
  if (!prv_has_entries()) {
    return ui_row_height(false, true);
  }
  const Entry *e = &g_picks.entries[index->row];
  return ui_row_height(e->desc[0] || e->added, selected);
}

static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (!prv_has_entries()) {
    const char *text = g_picks.loading ? "Loading…" : "Nothing here yet";
    GRect b = layer_get_bounds(cell);
    graphics_context_set_text_color(ctx, menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack);
    const int16_t h = ui_title_height();
    graphics_draw_text(ctx, text, ui_title_font(),
                       GRect(4, (b.size.h - h) / 2 - h / 8, b.size.w - 8, h), GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
    return;
  }
  const Entry *e = &g_picks.entries[index->row];
  if (s_kind == KIND_LISTS) {
    ui_draw_action(ctx, cell, 'l', e->name, e->desc);
    return;
  }
  char subtitle[DESC_LEN + 12];
  if (e->added) {
    snprintf(subtitle, sizeof(subtitle), e->desc[0] ? "Added · %s" : "Added", e->desc);
  } else {
    utf8_copy(subtitle, e->desc, sizeof(subtitle));
  }
  ui_draw_entry(ctx, cell, e->name, subtitle, e->icon, SLOT_RESERVE, false);
}

static void prv_select(MenuLayer *menu, MenuIndex *index, void *context) {
  if (!prv_has_entries()) {
    return;
  }
  Entry *e = &g_picks.entries[index->row];
  if (s_kind == KIND_LISTS) {
    comm_select_list(e->id);
    utf8_copy(g_list.list_name, e->name, sizeof(g_list.list_name));
    g_list.status = STATUS_LOADING;
    g_list.count = 0;
    g_list.from_cache = false;
    list_window_update();
    window_stack_remove(s_window, true);
    return;
  }
  comm_add(e->name, e->desc, false);
  e->added = true;
  vibes_short_pulse();
  menu_layer_reload_data(s_menu);
}

static void prv_select_long(MenuLayer *menu, MenuIndex *index, void *context) {
  if (prv_has_entries() && s_kind != KIND_LISTS) {
    menu_open_pick_amount(&g_picks.entries[index->row]);
  }
}

static void prv_layout(void) {
  Layer *root = window_get_root_layer(s_window);
  GRect area = layer_get_unobstructed_bounds(root);
  const int16_t bar = STATUS_BAR_LAYER_HEIGHT;
  layer_set_frame(status_bar_layer_get_layer(s_status_bar), GRect(0, 0, area.size.w, bar));
  layer_set_frame(menu_layer_get_layer(s_menu),
                  GRect(0, bar, area.size.w, area.origin.y + area.size.h - bar));
}

static void prv_unobstructed_change(AnimationProgress progress, void *context) {
  prv_layout();
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_status_bar = ui_status_bar_create(root);
  s_menu = menu_layer_create(layer_get_bounds(root));
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_num_rows,
    .get_header_height = prv_header_height,
    .draw_header = prv_draw_header,
    .get_cell_height = prv_cell_height,
    .draw_row = prv_draw_row,
    .select_click = prv_select,
    .select_long_click = prv_select_long,
  });
  menu_layer_set_highlight_colors(s_menu, ACCENT_COLOR, GColorWhite);
  menu_layer_set_click_config_onto_window(s_menu, window);
  layer_add_child(root, menu_layer_get_layer(s_menu));
}

// The unobstructed area service has one subscriber per app: whichever window is on top
static void prv_appear(Window *window) {
  prv_layout();
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){.change = prv_unobstructed_change}, NULL);
}

static void prv_disappear(Window *window) {
  unobstructed_area_service_unsubscribe();
}

static void prv_unload(Window *window) {
  ui_toast_detach();
  menu_layer_destroy(s_menu);
  s_menu = NULL;
  status_bar_layer_destroy(s_status_bar);
  window_destroy(s_window);
  s_window = NULL;
}

void pick_window_update(void) {
  if (s_menu) {
    menu_layer_reload_data(s_menu);
  }
}

void pick_window_redraw(void) {
  if (s_menu) {
    layer_mark_dirty(menu_layer_get_layer(s_menu));
  }
}

void pick_window_push(Kind kind) {
  if (s_window) {
    return;
  }
  s_kind = kind;
  comm_get_picks(kind);
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_load,
    .unload = prv_unload,
    .appear = prv_appear,
    .disappear = prv_disappear,
  });
  window_stack_push(s_window, true);
}
