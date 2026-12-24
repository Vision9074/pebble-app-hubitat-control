// Screen sizes in play: aplite, basalt, diorite and flint are 144x168; chalk is
// 180x180 and emery 200x228; gabbro is 260x260 and carries a bigger face again.
// Keyed off the actual bounds rather than the platform, so a new size slots in.
// Colours live in look.h.

#pragma once

#include <pebble.h>

typedef enum {
  ScreenSmall = 0,
  ScreenMedium,
  ScreenLarge
} ScreenTier;

static inline ScreenTier theme_tier(GRect bounds) {
  if (bounds.size.w >= 220)
    return ScreenLarge;
  if (bounds.size.w >= 180)
    return ScreenMedium;
  return ScreenSmall;
}
