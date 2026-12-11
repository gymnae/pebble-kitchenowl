#include "app.h"
#include "cache.h"
#include "comm.h"
#include "icons.h"
#include "ui.h"
#include "windows.h"

ListModel g_list;
PickModel g_picks;

#define CONNECT_TIMEOUT_MS 8000

static AppTimer *s_connect_timer;

Window *top_window(void) {
  return window_stack_get_top_window();
}

static void prv_list_changed(void) {
  if (g_list.status == STATUS_OK && !g_list.from_cache) {
    cache_save_list();
  }
  list_window_update();
}

static void prv_picks_changed(void) {
  pick_window_update();
}

static void prv_icons_changed(void) {
  list_window_redraw();
  pick_window_redraw();
}

static void prv_info(const char *message) {
  ui_toast(top_window(), message);
}

static void prv_scales(uint8_t text, uint8_t icon) {
  const uint8_t old_icon = ui_icon_size();
  if (!ui_set_scales(text, icon)) {
    return;
  }
  if (ui_icon_size() != old_icon) {
    // Icons of the old size are useless; the refresh asks for the new size
    icons_deinit();
    comm_refresh();
  }
  list_window_update();
  pick_window_update();
}

static void prv_send_failed(void) {
  ui_toast(top_window(), "Phone not reachable");
}

static void prv_connect_timeout(void *data) {
  s_connect_timer = NULL;
  if (!comm_phone_ready()) {
    if (g_list.status == STATUS_LOADING) {
      g_list.status = STATUS_ERROR;
      utf8_copy(g_list.message, "Phone not connected", sizeof(g_list.message));
      list_window_update();
    }
  }
}

static void prv_init(void) {
  ui_init();
  g_list.status = STATUS_LOADING;
  cache_load_list();

  comm_init((CommHandlers){
    .list_changed = prv_list_changed,
    .picks_changed = prv_picks_changed,
    .icons_changed = prv_icons_changed,
    .info = prv_info,
    .send_failed = prv_send_failed,
    .scales = prv_scales,
  });

#if defined(PBL_TOUCH)
  // Let taps and swipes drive menus and action menus
  app_touch_navigation_enable(true);
#endif

  list_window_push();

  // Ticks made right before the app was closed last time
  int32_t pending[16];
  int n = cache_take_pending_ticks(pending, 16);
  for (int i = 0; i < n; i++) {
    comm_tick(pending[i]);
  }
  // Queued until PebbleKit JS reports it is ready
  comm_refresh();
  s_connect_timer = app_timer_register(CONNECT_TIMEOUT_MS, prv_connect_timeout, NULL);
}

static void prv_deinit(void) {
  if (s_connect_timer) {
    app_timer_cancel(s_connect_timer);
  }
  // Items ticked in the last seconds are sent at the next launch
  cache_save_pending_ticks();
  voice_deinit();
  ui_toast_deinit();
  comm_deinit();
  icons_deinit();
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
