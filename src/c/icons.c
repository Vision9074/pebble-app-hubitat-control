#include "icons.h"

#include <string.h>

// Points on a 24 x 24 grid. LIFT raises the pen, END finishes.
#define LIFT -1
#define END -2

static const int8_t BULB[] = {
  8,15, 8,13, 6,11, 6,8, 7,5, 10,3, 14,3, 17,5, 18,8, 18,11, 16,13, 16,15, 8,15,
  LIFT, 9,18, 15,18, LIFT, 10,21, 14,21, END};
static const int8_t POWER[] = {
  12,3, 12,11, LIFT, 7,5, 4,9, 4,14, 7,19, 12,21, 17,19, 20,14, 20,9, 17,5, END};
static const int8_t SPEAKER[] = {
  4,9, 4,15, 8,15, 13,19, 13,5, 8,9, 4,9, LIFT, 17,8, 19,10, 19,14, 17,16, END};
static const int8_t LOCKED[] = {
  5,11, 19,11, 19,21, 5,21, 5,11, LIFT, 8,11, 8,6, 10,3, 14,3, 16,6, 16,11, END};
static const int8_t UNLOCKED[] = {
  5,11, 19,11, 19,21, 5,21, 5,11, LIFT, 8,11, 8,6, 10,3, 14,3, 16,6, END};
static const int8_t GARAGE[] = {
  3,21, 3,9, 12,3, 21,9, 21,21, LIFT, 7,21, 7,12, 17,12, 17,21,
  LIFT, 7,16, 17,16, END};
static const int8_t SHADE[] = {
  3,4, 21,4, LIFT, 6,4, 6,16, 18,16, 18,4, LIFT, 6,8, 18,8, LIFT, 6,12, 18,12,
  LIFT, 12,16, 12,20, END};
static const int8_t BUTTON[] = {
  8,3, 16,3, 21,8, 21,16, 16,21, 8,21, 3,16, 3,8, 8,3,
  LIFT, 9,12, 12,9, 15,12, 12,15, 9,12, END};
static const int8_t THERMOMETER[] = {
  10,14, 10,5, 11,3, 13,3, 14,5, 14,14, 16,17, 15,20, 12,21, 9,20, 8,17, 10,14,
  END};
static const int8_t SENSOR[] = {
  10,10, 14,10, 14,14, 10,14, 10,10, LIFT, 6,5, 3,9, 3,15, 6,19,
  LIFT, 18,5, 21,9, 21,15, 18,19, END};

static bool named_like_a_light(const char *name) {
  static const char *const WORDS[] = {"light", "lamp", "bulb"};

  for (; *name; name++)
    for (unsigned w = 0; w < ARRAY_LENGTH(WORDS); w++) {
      const char *a = name;
      const char *b = WORDS[w];
      // Setting bit 5 lowers a letter, which is all these words contain.
      while (*b && *a && (*a | 0x20) == *b) {
        a++;
        b++;
      }
      if (!*b)
        return true;
    }
  return false;
}

static const int8_t *icon_for(const Device *d) {
  switch (d->kind) {
    case KindDimmer: return BULB;
    // A plain switch may well be a fan or a coffee maker.
    case KindSwitch: return named_like_a_light(d->name) ? BULB : POWER;
    case KindVolume: return SPEAKER;
    case KindLock: return d->value == ValUnlocked ? UNLOCKED : LOCKED;
    case KindDoor: return GARAGE;
    case KindShade: return SHADE;
    case KindButton: return BUTTON;
    // The degree sign's second UTF-8 byte appears in no other reading.
    default: return strchr(d->detail, '\xb0') ? THERMOMETER : SENSOR;
  }
}

void icon_draw(GContext *ctx, const Device *d, GPoint origin, int size,
               GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  // Only odd widths are honoured; an even one is silently drawn thinner.
  graphics_context_set_stroke_width(ctx, size >= 18 ? 3 : 1);

  const int8_t *p = icon_for(d);
  bool down = false;
  GPoint last = GPointZero;

  while (*p != END) {
    if (*p == LIFT) {
      down = false;
      p++;
      continue;
    }
    const GPoint next = GPoint(origin.x + (p[0] * size + 12) / 24,
                               origin.y + (p[1] * size + 12) / 24);
    if (down)
      graphics_draw_line(ctx, last, next);
    last = next;
    down = true;
    p += 2;
  }

  graphics_context_set_stroke_width(ctx, 1);
}
