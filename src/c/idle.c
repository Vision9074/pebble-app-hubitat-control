#include "idle.h"

#define IDLE_TIMEOUT_S 60
#define HOLD_MAX_S (10 * 60)

static AppTimer *s_timer;
static time_t s_hold_until;

static void expire(void *data) {
  s_timer = NULL;
  // Emptying the window stack ends the event loop, which is how a Pebble app
  // bows out and hands the screen back to the watchface.
  window_stack_pop_all(true);
}

static uint32_t wait_ms(void) {
  int left = s_hold_until ? (int)(s_hold_until - time(NULL)) : 0;
  if (left > HOLD_MAX_S)   // the clock was set back meanwhile
    left = HOLD_MAX_S;
  return (left > IDLE_TIMEOUT_S ? left : IDLE_TIMEOUT_S) * 1000;
}

void idle_hold(int seconds) {
  s_hold_until = seconds > 0 ? time(NULL) + seconds : 0;
  idle_poke();
}

void idle_poke(void) {
  const uint32_t wait = wait_ms();
  // Rescheduling fails once a timer has already fired, so fall back to a new
  // one rather than assuming the handle is still good.
  if (s_timer && app_timer_reschedule(s_timer, wait))
    return;

  s_timer = app_timer_register(wait, expire, NULL);
}

void idle_init(void) {
  idle_poke();
}

void idle_deinit(void) {
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
}
