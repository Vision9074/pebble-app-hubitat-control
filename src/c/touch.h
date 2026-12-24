// Hands the touch sensor from one window to the next. Windows overlap for a
// moment as they change over, and the one leaving must not switch off touch for
// the one that has just arrived.

#pragma once

#include <pebble.h>

#if defined(PBL_TOUCH)
void touch_begin(TouchServiceHandler handler);
// Does nothing if another handler has taken over since.
void touch_end(TouchServiceHandler handler);
#endif
