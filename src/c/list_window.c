#include "windows.h"
#include "comm.h"
#include "cache.h"
#include "ui.h"

// Section 0: "Add item" (once a list is selected). Section 1: the items, or one row that
// explains the state (loading, not connected, empty, ...).

#define TICK_DELAY_MS 2500
#define TOUCH_WINDOW_MS 600

static Window *s_window;
static MenuLayer *s_menu;
static StatusBarLayer *s_status_bar;
static AppTimer *s_tick_timer;
static char s_header[LIST_NAME_LEN + 16];
#if defined(PBL_TOUCH)
static uint32_t s_last_touch_ms;
static bool s_touch_subscribed;
#endif

Window *list_window_get(void) {
  return s_window;
}

static bool prv_has_list(void) {
  return g_list.status == STATUS_OK || g_list.from_cache ||
         (g_list.status == STATUS_ERROR && g_list.count > 0) ||
         (g_list.status == STATUS_LOADING && g_list.list_name[0]);
}

static bool prv_show_items(void) {
  return g_list.count > 0 && g_list.status != STATUS_NOT_CONFIGURED && g_list.status != STATUS_NO_LIST;
}

#if defined(PBL_TOUCH)
static uint32_t prv_now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}
#endif

// --- Ticking off ---

static void prv_commit(void *data) {
  s_tick_timer = NULL;
  list_window_commit_ticks();
}

void list_window_commit_ticks(void) {
  if (s_tick_timer) {
    app_timer_cancel(s_tick_timer);
    s_tick_timer = NULL;
  }
  int kept = 0;
  bool any = false;
  for (int i = 0; i < g_list.count; i++) {
    if (g_list.items[i].ticked) {
      comm_tick(g_list.items[i].id);
      any = true;
    } else {
      g_list.items[kept++] = g_list.items[i];
    }
  }
  g_list.count = kept;
  if (any) {
    cache_save_list();
    list_window_update();
  }
}

void list_window_toggle_tick(int32_t item_id) {
  for (int i = 0; i < g_list.count; i++) {
    Entry *e = &g_list.items[i];
    if (e->id == item_id) {
      e->ticked = !e->ticked;
      if (e->ticked) {
        static const uint32_t segments[] = {40};
        vibes_enqueue_custom_pattern((VibePattern){.durations = segments, .num_segments = 1});
      }
      break;
    }
  }
  // Every change restarts the delay, so several items can be ticked (or unticked) in a row
  if (s_tick_timer) {
    app_timer_reschedule(s_tick_timer, TICK_DELAY_MS);
  } else {
    s_tick_timer = app_timer_register(TICK_DELAY_MS, prv_commit, NULL);
  }
  if (s_menu) {
    layer_mark_dirty(menu_layer_get_layer(s_menu));
  }
}

// --- Info row ---

static void prv_info(const char **title, const char **subtitle) {
  switch (g_list.status) {
    case STATUS_NOT_CONFIGURED:
      *title = "Not connected";
      *subtitle = "Open the app settings on your phone";
      break;
    case STATUS_NO_LIST:
      *title = "Choose a list";
      *subtitle = "Select to pick one";
      break;
    case STATUS_ERROR:
      *title = "Couldn't sync";
      *subtitle = g_list.message[0] ? g_list.message : "Select to retry";
      break;
    case STATUS_LOADING:
      *title = "Loading…";
      *subtitle = NULL;
      break;
    default:
      *title = "All done!";
      *subtitle = "Nothing left on this list";
      break;
  }
}

// --- Menu callbacks ---

static uint16_t prv_num_sections(MenuLayer *menu, void *context) {
  return 2;
}

static uint16_t prv_num_rows(MenuLayer *menu, uint16_t section, void *context) {
  if (section == 0) {
    return prv_has_list() ? 1 : 0;
  }
  return prv_show_items() ? g_list.count : 1;
}

static int16_t prv_header_height(MenuLayer *menu, uint16_t section, void *context) {
#if defined(PBL_ROUND)
  return 0;
#else
  return (section == 1 && prv_show_items() && s_header[0]) ? MENU_CELL_BASIC_HEADER_HEIGHT : 0;
#endif
}

static void prv_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  menu_cell_basic_header_draw(ctx, cell, s_header);
}

static int16_t prv_cell_height(MenuLayer *menu, MenuIndex *index, void *context) {
  bool selected = menu_layer_is_index_selected(menu, index);
  if (index->section == 0) {
    return ui_row_height(PBL_IF_ROUND_ELSE(s_header[0] != 0, false), selected);
  }
  if (!prv_show_items()) {
    return ui_row_height(true, true) + PBL_IF_ROUND_ELSE(20, 16);
  }
  return ui_row_height(g_list.items[index->row].desc[0] != 0, selected);
}

static void prv_draw_info(GContext *ctx, const Layer *cell) {
  const char *title, *subtitle;
  prv_info(&title, &subtitle);
  GRect b = layer_get_bounds(cell);
  const GColor fg = menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack;
  graphics_context_set_text_color(ctx, fg);
  const int16_t inset = PBL_IF_ROUND_ELSE(22, 6);
  const int16_t title_h = ui_title_height();
  GRect r = GRect(inset, 2, b.size.w - 2 * inset, title_h);
  graphics_draw_text(ctx, title, ui_title_font(), r,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  if (subtitle) {
    r = GRect(inset, title_h, b.size.w - 2 * inset, b.size.h - title_h - 2);
    graphics_draw_text(ctx, subtitle, ui_sub_font(), r,
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  }
}

static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (index->section == 0) {
    ui_draw_action(ctx, cell, '+', "Add item", PBL_IF_ROUND_ELSE(s_header, NULL));
    return;
  }
  if (!prv_show_items()) {
    prv_draw_info(ctx, cell);
    return;
  }
  const Entry *e = &g_list.items[index->row];
  ui_draw_entry(ctx, cell, e->name, e->desc, e->icon, SLOT_BOX, e->ticked);
}

static bool prv_recent_touch(void) {
#if defined(PBL_TOUCH)
  return s_touch_subscribed && prv_now_ms() - s_last_touch_ms < TOUCH_WINDOW_MS;
#else
  return false;
#endif
}

static void prv_select(MenuLayer *menu, MenuIndex *index, void *context) {
  if (index->section == 0) {
    menu_open_add();
    return;
  }
  if (!prv_show_items()) {
    switch (g_list.status) {
      case STATUS_NO_LIST:
        pick_window_push(KIND_LISTS);
        break;
      case STATUS_NOT_CONFIGURED:
        vibes_short_pulse();
        break;
      default:
        comm_refresh();
        ui_toast(s_window, "Refreshing…");
        break;
    }
    return;
  }
  const Entry *e = &g_list.items[index->row];
  // Touch has no long press, so a tap opens the item menu, with "Done" first
  if (prv_recent_touch()) {
    menu_open_item(e->id);
  } else {
    list_window_toggle_tick(e->id);
  }
}

static void prv_select_long(MenuLayer *menu, MenuIndex *index, void *context) {
  if (index->section == 0) {
    voice_start(s_window);
  } else if (prv_show_items()) {
    menu_open_item(g_list.items[index->row].id);
  } else if (g_list.status != STATUS_NOT_CONFIGURED) {
    pick_window_push(KIND_LISTS);
  }
}

// --- Touch ---

#if defined(PBL_TOUCH)
static void prv_touch(const TouchEvent *event, void *context) {
  s_last_touch_ms = prv_now_ms();
}
#endif

static void prv_layout(void);
static void prv_unobstructed_change(AnimationProgress progress, void *context);

static void prv_appear(Window *window) {
  prv_layout();
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers){.change = prv_unobstructed_change}, NULL);
#if defined(PBL_TOUCH)
  if (touch_service_is_enabled()) {
    touch_service_subscribe(prv_touch, NULL);
    s_touch_subscribed = true;
  }
#endif
}

static void prv_disappear(Window *window) {
  unobstructed_area_service_unsubscribe();
#if defined(PBL_TOUCH)
  if (s_touch_subscribed) {
    touch_service_unsubscribe();
    s_touch_subscribed = false;
  }
#endif
}

// --- Layout ---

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
    .get_num_sections = prv_num_sections,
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
  list_window_update();
}

static void prv_unload(Window *window) {
  ui_toast_detach();
  menu_layer_destroy(s_menu);
  s_menu = NULL;
  status_bar_layer_destroy(s_status_bar);
  window_destroy(s_window);
  s_window = NULL;
}

void list_window_update(void) {
  if (!s_menu) {
    return;
  }
  if (g_list.list_name[0]) {
    if (g_list.from_cache || g_list.status == STATUS_ERROR) {
      snprintf(s_header, sizeof(s_header), "%s · offline", g_list.list_name);
    } else {
      snprintf(s_header, sizeof(s_header), "%s", g_list.list_name);
    }
  } else {
    s_header[0] = '\0';
  }
  menu_layer_reload_data(s_menu);
}

void list_window_redraw(void) {
  if (s_menu) {
    layer_mark_dirty(menu_layer_get_layer(s_menu));
  }
}

void list_window_push(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_load,
    .unload = prv_unload,
    .appear = prv_appear,
    .disappear = prv_disappear,
  });
  window_stack_push(s_window, true);
}
