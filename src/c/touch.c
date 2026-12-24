#include "touch.h"

#if defined(PBL_TOUCH)
static TouchServiceHandler s_handler;

void touch_begin(TouchServiceHandler handler) {
  // Off in the watch's own settings: the buttons still do everything.
  if (!touch_service_is_enabled())
    return;
  s_handler = handler;
  touch_service_subscribe(handler, NULL);
}

void touch_end(TouchServiceHandler handler) {
  if (s_handler != handler)
    return;
  s_handler = NULL;
  touch_service_unsubscribe();
}
#endif
