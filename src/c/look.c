#include "look.h"

#include "theme.h"

#define COLOR_BYTES (TILE_STATES * 4 + 5)

static Look s_look;
static bool s_hubitat = true;

static int nibble(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

#if !defined(PBL_COLOR)
// Two colours leave no room for choice: whatever is on is the opposite of the
// tiles that are not. The themes differ in which way round that goes.
static void use_black_and_white(void) {
  for (int i = 0; i < TILE_STATES; i++) {
    const bool lit = i == TileOn || i == TileSpeaker || i == TileOpen;
    const bool white = s_hubitat ? !lit : lit;
    s_look.bg[i] = white ? GColorWhite : GColorBlack;
    s_look.fg[i] = white ? GColorBlack : GColorWhite;
    s_look.circle[i] = s_hubitat ? s_look.fg[i] : s_look.bg[i];
    s_look.ink[i] = s_hubitat ? s_look.bg[i] : s_look.fg[i];
  }
  s_look.gap = GColorBlack;
  s_look.pick = GColorWhite;
  s_look.pick_inner = GColorBlack;
  s_look.dots = GColorBlack;
  s_look.dots_ink = GColorWhite;
}
#endif

bool look_parse(const char *text) {
  if (!text || (text[0] != 'H' && text[0] != 'G'))
    return false;

  uint8_t raw[COLOR_BYTES];
  for (int i = 0; i < COLOR_BYTES; i++) {
    // Checked one at a time, so a short string is never read past its end.
    const int hi = nibble(text[1 + i * 2]);
    if (hi < 0)
      return false;
    const int lo = nibble(text[2 + i * 2]);
    if (lo < 0)
      return false;
    raw[i] = (uint8_t)(hi << 4 | lo);
  }

  s_hubitat = text[0] == 'H';

#if defined(PBL_COLOR)
  // Same order on both sides: see encode() in look.js.
  for (int i = 0; i < TILE_STATES; i++) {
    s_look.bg[i].argb = raw[i];
    s_look.fg[i].argb = raw[TILE_STATES + i];
    s_look.circle[i].argb = raw[TILE_STATES * 2 + i];
    s_look.ink[i].argb = raw[TILE_STATES * 3 + i];
  }
  s_look.gap.argb = raw[TILE_STATES * 4];
  s_look.pick.argb = raw[TILE_STATES * 4 + 1];
  s_look.pick_inner.argb = raw[TILE_STATES * 4 + 2];
  s_look.dots.argb = raw[TILE_STATES * 4 + 3];
  s_look.dots_ink.argb = raw[TILE_STATES * 4 + 4];
#else
  (void)raw;   // nothing to colour, but the theme above still counts
  use_black_and_white();
#endif

  return true;
}

void look_init(void) {
  // The Hubitat theme with nothing changed, until the phone says otherwise.
  look_parse("HC8C8F5FFFFC0C0C0C0C0FFFFFFEAEAC4C4E0C0C0EEC0FFD8C0");
}

const Look *look(void) {
  return &s_look;
}

bool look_is_hubitat(void) {
  return s_hubitat;
}

TileState look_state(const Device *d) {
  switch (d->kind) {
    case KindSensor:
      return TileSensor;
    case KindLock:
      return d->value == ValUnlocked ? TileOpen : TileOff;
    case KindDoor:
    case KindShade:
      return d->value == ValOpen ? TileOpen : TileOff;
    case KindVolume:
      return d->value == ValOn ? TileSpeaker : TileOff;
    default:
      return d->value == ValOn ? TileOn : TileOff;
  }
}

GColor look_page(void) {
  return s_hubitat ? GColorWhite : GColorBlack;
}

GColor look_text(void) {
  return s_hubitat ? GColorBlack : GColorWhite;
}

GColor look_dim(void) {
  return PBL_IF_COLOR_ELSE(s_hubitat ? GColorDarkGray : GColorLightGray,
                           look_text());
}

GColor look_accent(void) {
#if defined(PBL_COLOR)
  const GColor wanted = s_hubitat ? s_look.bg[TileOn] : GColorPictonBlue;
  if (!gcolor_equal(wanted, look_page()))
    return wanted;
#endif
  return look_text();
}

GColor look_on_accent(void) {
#if defined(PBL_COLOR)
  if (!s_hubitat)
    return GColorBlack;
  if (!gcolor_equal(s_look.bg[TileOn], look_page()))
    return gcolor_legible_over(s_look.bg[TileOn]);
#endif
  return look_page();
}

int look_bar_height(GRect bounds) {
  return theme_tier(bounds) == ScreenSmall ? 22 : 28;
}

void look_draw_bar(GContext *ctx, GRect bounds, const char *title) {
  const bool small = theme_tier(bounds) == ScreenSmall;
  const GRect bar = GRect(0, 0, bounds.size.w, look_bar_height(bounds));

  graphics_context_set_fill_color(ctx, s_look.dots);
  graphics_fill_rect(ctx, bar, 0, GCornerNone);
  graphics_context_set_text_color(ctx, s_look.dots_ink);
  graphics_draw_text(ctx, title,
                     fonts_get_system_font(small ? FONT_KEY_GOTHIC_18_BOLD
                                                 : FONT_KEY_GOTHIC_24_BOLD),
                     GRect(6, small ? -2 : -3, bar.size.w - 12, bar.size.h + 4),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}
