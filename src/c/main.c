// Hubitat Control - a Pebble app for driving Hubitat devices through the
// hub's Maker API, over the local network or Hubitat's cloud relay.
//
// The watch holds no credentials and makes no HTTP calls; the phone-side
// JavaScript in src/pkjs owns the hub connection and hands the watch a device
// table over AppMessage. See README.md.

#include <pebble.h>

#include "app.h"
#include "comm.h"
#include "device_list.h"
#include "device_window.h"
#include "devices.h"
#include "idle.h"
#include "tiles.h"

void app_devices_reloaded(void) {
  device_list_reload();
  tiles_reload();
}

void app_states_updated(void) {
  device_list_reload();
  device_window_states_updated();
  tiles_reload();
}

void app_status_changed(void) {
  tiles_reload();
  device_list_reload();
}

static void init(void) {
#if defined(PBL_TOUCH)
  // Lets a finger scroll and tap the device list. The tiles and the control
  // screen read touches themselves and opt their windows back out.
  app_touch_navigation_enable(true);
#endif

  tiles_init();   // before comm_init, which may already report a problem
  comm_init();
  tiles_push();
  idle_init();
}

#if !defined(PBL_PLATFORM_APLITE)
// The line under the app's name in the watch's launcher, as things stood when
// the app closed. It carries the time and drops away after an hour, because the
// house carries on changing and the watch would not know.
static void write_glance(AppGlanceReloadSession *session, size_t limit,
                         void *context) {
  if (limit < 1 || devices_state_age() < 0 || comm_link_state() == LinkError)
    return;   // the old line has already been cleared

  int on = 0;
  int open = 0;
  bool known = false;
  for (int i = 0; i < devices_count(); i++) {
    const Device *d = device_at(i);
    if (d->kind == KindSensor || d->value == ValUnknown)
      continue;
    known = true;
    on += d->value == ValOn;
    open += d->value == ValOpen || d->value == ValUnlocked;
  }
  if (!known)
    return;

  char at[10];
  char text[40];
  clock_copy_time_string(at, sizeof(at));
  if (open)
    snprintf(text, sizeof(text), "%d on, %d open at %s", on, open, at);
  else
    snprintf(text, sizeof(text), "%d on at %s", on, at);

  app_glance_add_slice(session, (AppGlanceSlice){
    .layout = {
      .icon = APP_GLANCE_SLICE_DEFAULT_ICON,
      .subtitle_template_string = text
    },
    .expiration_time = time(NULL) + SECONDS_PER_HOUR
  });
}
#endif

static void deinit(void) {
#if !defined(PBL_PLATFORM_APLITE)
  app_glance_reload(write_glance, NULL);
#endif
  idle_deinit();
  comm_deinit();
  device_window_deinit();
  device_list_deinit();
  tiles_deinit();
  devices_free();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
  return 0;
}
