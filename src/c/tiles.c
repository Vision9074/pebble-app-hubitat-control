#include "tiles.h"

#include <stdlib.h>
#include <string.h>

#include "comm.h"
#include "device_list.h"
#include "device_window.h"
#include "devices.h"
#include "icons.h"
#include "idle.h"
#include "look.h"
#include "theme.h"
#include "touch.h"

#define PER_PAGE 4
#define TILE_MAX 16

// Persist key 1 belongs to comm.c.
#define PERSIST_KEY_HOME 2
#define HOME_TEXT_LEN 200

#define GAP 4
// How far the highlight reaches into a tile. Without colour the line inside the
// outline is all that marks a white tile, so it is drawn heavier there.
#define INNER PBL_IF_COLOR_ELSE(4, 5)
#define HOLD_MS 500

typedef enum {
  RowDevices = 0,
  RowRefresh,
  RowMode,
  RowStatus,
  MENU_ROWS
} MenuRow;

static Window *s_window;
static Layer *s_layer;

static int32_t s_ids[TILE_MAX];
static int s_slots;     // always whole pages; an id of 0 is an empty space

static int s_page;
static int s_sel;       // tile 0-3, or a MenuRow on the menu page
#if defined(PBL_TOUCH)
static bool s_show_sel = false;
#else
static bool s_show_sel = true;
#endif

// ------------------------------------------------------------------ pages ---

// With nothing chosen there is still one page, which says how to choose.
static int tile_pages(void) {
  return s_slots ? s_slots / PER_PAGE : 1;
}

static bool on_menu(void) {
  return s_page == tile_pages();
}

static int32_t slot_id(int page, int tile) {
  const int slot = page * PER_PAGE + tile;
  return slot < s_slots ? s_ids[slot] : 0;
}

static Device *tile_device(int tile) {
  const int32_t id = slot_id(s_page, tile);
  return id ? device_by_id(id) : NULL;
}

static bool selectable(int page, int index) {
  if (page == tile_pages())
    return index >= 0 && index < MENU_ROWS;
  return index >= 0 && index < PER_PAGE && slot_id(page, index) != 0;
}

static void select_first(int from, int step) {
  s_sel = from;
  while (s_sel >= 0 && s_sel < PER_PAGE && !selectable(s_page, s_sel))
    s_sel += step;
  if (s_sel < 0 || s_sel >= PER_PAGE)
    s_sel = 0;
}

static void redraw(void) {
  if (s_layer)
    layer_mark_dirty(s_layer);
}

static void turn_page(int dir) {
  const int pages = tile_pages() + 1;
  s_page = (s_page + dir + pages) % pages;
  select_first(0, 1);
  redraw();
}

static void move(int dir) {
  int next = s_sel + dir;
  while (next >= 0 && next < PER_PAGE && !selectable(s_page, next))
    next += dir;

  if (selectable(s_page, next)) {
    s_sel = next;
  } else {
    turn_page(dir);
    // Going up carries on from the bottom of a tile page, but the menu always
    // starts at its first row.
    if (dir < 0 && !on_menu())
      select_first(PER_PAGE - 1, -1);
  }
  redraw();
}

// ----------------------------------------------------------- configuration ---

static bool configure(const char *text) {
  if (!look_parse(text))
    return false;

  s_slots = 0;
  memset(s_ids, 0, sizeof(s_ids));

  const char *p = strchr(text, '|');
  if (p && p[1]) {
    while (p && s_slots < TILE_MAX) {
      s_ids[s_slots++] = atoi(p + 1);
      p = strchr(p + 1, ',');
    }
  }
  // The phone sends whole pages; round up in case it ever does not.
  s_slots = (s_slots + PER_PAGE - 1) / PER_PAGE * PER_PAGE;

  if (s_page > tile_pages())
    s_page = tile_pages();
  if (!selectable(s_page, s_sel))
    select_first(0, 1);
  return true;
}

void tiles_init(void) {
  look_init();

  char *text = malloc(HOME_TEXT_LEN);
  if (!text)
    return;
  if (persist_read_string(PERSIST_KEY_HOME, text, HOME_TEXT_LEN) > 0)
    configure(text);
  free(text);
}

void tiles_configure(const char *text) {
  if (!text || strlen(text) >= HOME_TEXT_LEN)
    return;

  // The phone repeats this at every launch, so skip the flash write - and the
  // redraw - when nothing is new.
  char *known = malloc(HOME_TEXT_LEN);
  if (known) {
    known[0] = '\0';
    persist_read_string(PERSIST_KEY_HOME, known, HOME_TEXT_LEN);
    const bool same = strcmp(known, text) == 0;
    free(known);
    if (same)
      return;
  }

  if (configure(text)) {
    persist_write_string(PERSIST_KEY_HOME, text);
    if (s_window)
      window_set_background_color(s_window, look()->gap);
    redraw();
  }
}

// ---------------------------------------------------------------- actions ---

static void act_on_menu(int row) {
  switch (row) {
    case RowDevices:
      device_list_push();
      break;

    case RowRefresh:
      // Discards the phone's cached list, so devices added on the hub since the
      // last fetch appear.
      comm_request_list(true);
      break;

    case RowMode:
      // Nothing to toggle to when the hub has no cloud route.
      if (comm_mode() == MODE_LOCAL && !comm_cloud_available())
        break;
      comm_set_mode(comm_mode() == MODE_CLOUD ? MODE_LOCAL : MODE_CLOUD);
      // The list itself is unchanged; only the route to the hub moved.
      comm_request_states();
      break;

    default:
      comm_request_states();
      break;
  }
  redraw();
}

static void act(int index) {
  if (on_menu()) {
    act_on_menu(index);
    return;
  }

  if (!s_slots) {
    device_list_push();
    return;
  }

  // Nothing read yet: the only useful thing a press can do is try again.
  if (devices_count() == 0) {
    if (comm_link_state() == LinkError)
      comm_request_list(true);
    return;
  }

  Device *d = tile_device(index);
  if (d) {
    device_quick_action(d);
    redraw();
  }
}

static void open_controls(int index) {
  if (on_menu() || !s_slots) {
    act(index);
    return;
  }

  const Device *d = tile_device(index);
  if (d)
    device_window_push(d->id);
}

// ---------------------------------------------------------------- buttons ---

// On a touch watch the highlight stays away until a button is used, and the
// first press only brings it back: nothing should switch before it is shown.
static bool reveal(void) {
  idle_poke();
  if (s_show_sel || on_menu() || !s_slots)
    return false;
  s_show_sel = true;
  select_first(0, 1);
  redraw();
  return true;
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  if (!reveal())
    move(-1);
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  if (!reveal())
    move(1);
}

static void up_long_click(ClickRecognizerRef recognizer, void *context) {
  idle_poke();
  turn_page(-1);
}

static void down_long_click(ClickRecognizerRef recognizer, void *context) {
  idle_poke();
  turn_page(1);
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  if (!reveal())
    act(s_sel);
}

static void select_long_click(ClickRecognizerRef recognizer, void *context) {
  if (!reveal())
    open_controls(s_sel);
}

static void back_click(ClickRecognizerRef recognizer, void *context) {
  idle_poke();
  // Back from the menu returns to the tiles; back from the tiles leaves.
  if (on_menu())
    turn_page(-1);
  else
    window_stack_pop(true);
}

static void click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
  window_long_click_subscribe(BUTTON_ID_UP, HOLD_MS, up_long_click, NULL);
  window_long_click_subscribe(BUTTON_ID_DOWN, HOLD_MS, down_long_click, NULL);
  window_long_click_subscribe(BUTTON_ID_SELECT, HOLD_MS, select_long_click, NULL);
}

// ---------------------------------------------------------------- drawing ---

// The parts of the screen, shared by drawing and by touch.
typedef struct {
  GRect grid;       // where the tiles go
  int across;       // height of the band between the two rows
  GRect notice;     // problem text; empty when all is well
} Plan;

static Plan plan_page(GRect bounds) {
  const int edge = PBL_IF_RECT_ELSE(PBL_IF_COLOR_ELSE(look_is_hubitat() ? 3 : 0, 0), 0);
  Plan p = {
    .grid = grect_inset(bounds, GEdgeInsets(edge)),
    .across = GAP,
    .notice = GRectZero
  };

  if (comm_link_state() == LinkError) {
    const int h = theme_tier(bounds) == ScreenSmall ? 18 : 24;
#if defined(PBL_ROUND)
    // The foot of a circle is too narrow for words, so they go across the middle.
    p.across = h;
    p.notice = GRect(0, (bounds.size.h - h) / 2, bounds.size.w, h);
#else
    p.grid.size.h -= h;
    p.notice = GRect(0, bounds.size.h - h, bounds.size.w, h);
#endif
  }
  return p;
}

static GRect tile_frame(const Plan *p, int tile) {
  const int w = (p->grid.size.w - GAP) / 2;
  const int h = (p->grid.size.h - p->across) / 2;
  return GRect(p->grid.origin.x + (tile & 1) * (w + GAP),
               p->grid.origin.y + (tile >> 1) * (h + p->across), w, h);
}

static void draw_text(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment align) {
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis,
                     align, NULL);
}

static int text_height(const char *text, GFont font, int w, int max_h) {
  const GSize size = graphics_text_layout_get_content_size(
      text, font, GRect(0, 0, w, max_h), GTextOverflowModeTrailingEllipsis,
      GTextAlignmentLeft);
  return size.h < max_h ? size.h : max_h;
}

#if !defined(PBL_ROUND)
static int text_width(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(
      text, font, GRect(0, 0, 200, 40), GTextOverflowModeTrailingEllipsis,
      GTextAlignmentLeft).w;
}

static void draw_bar(GContext *ctx, GRect r, int level, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_draw_rect(ctx, r);
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(r.origin.x, r.origin.y,
                                r.size.w * level / 100, r.size.h), 0, GCornerNone);
}
#endif

typedef struct {
  GFont name;
  GFont narrow;   // for a name too long for the bold
  GFont state;
  int name_line;
  int state_line;
  int badge;
  int pad;
} Type;

static Type tile_type(ScreenTier tier) {
#if defined(PBL_ROUND)
  if (tier != ScreenLarge)
    return (Type){fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                  fonts_get_system_font(FONT_KEY_GOTHIC_14),
                  fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), 14, 18, 16, 0};
  return (Type){fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                fonts_get_system_font(FONT_KEY_GOTHIC_18),
                fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD), 18, 24, 24, 0};
#else
  if (tier == ScreenSmall)
    return (Type){fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                  fonts_get_system_font(FONT_KEY_GOTHIC_14),
                  fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), 14, 18, 20,
                  PBL_IF_COLOR_ELSE(5, 6)};
  return (Type){fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                fonts_get_system_font(FONT_KEY_GOTHIC_18),
                fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD), 18, 28, 28, 8};
#endif
}

#if defined(PBL_ROUND)
// A quarter of the glass. The screen itself trims the outside corner; only the
// highlight has to follow the curve.
static void draw_shape(GContext *ctx, GRect bounds, GRect f, int tile,
                       TileState state, bool selected) {
  const Look *l = look();
  if (!selected) {
    graphics_context_set_fill_color(ctx, l->bg[state]);
    graphics_fill_rect(ctx, f, 0, GCornerNone);
    return;
  }

  const int32_t start = DEG_TO_TRIGANGLE(tile == 0 ? 270 : tile == 1 ? 0 :
                                         tile == 2 ? 180 : 90);
  const int32_t end = start + DEG_TO_TRIGANGLE(90);
  const GColor rings[] = {l->pick, l->pick_inner, l->bg[state]};
  static const uint8_t INSETS[] = {0, 3, INNER};

  for (int i = 0; i < 3; i++) {
    graphics_context_set_fill_color(ctx, rings[i]);
    const GRect circle = grect_inset(bounds, GEdgeInsets(INSETS[i]));
    graphics_fill_radial(ctx, circle, GOvalScaleModeFitCircle,
                         circle.size.w / 2, start, end);
  }

  // The two straight sides, drawn over the wedge; then the gaps, which the
  // wedge has run into.
  const int side_x = tile & 1 ? f.origin.x : f.origin.x + f.size.w - 1;
  const int side_y = tile >> 1 ? f.origin.y : f.origin.y + f.size.h - 1;
  const int in_x = tile & 1 ? 1 : -1;
  const int in_y = tile >> 1 ? 1 : -1;
  for (int i = 0; i < INNER; i++) {
    graphics_context_set_stroke_color(ctx, i < 3 ? l->pick : l->pick_inner);
    const int trim = i < 3 ? 0 : 6;
    const int x = side_x + in_x * i;
    const int y = side_y + in_y * i;
    graphics_draw_line(ctx, GPoint(x, side_y + in_y * (i < 3 ? 0 : 3)),
                       GPoint(x, side_y + in_y * (f.size.h - trim)));
    graphics_draw_line(ctx, GPoint(side_x + in_x * (i < 3 ? 0 : 3), y),
                       GPoint(side_x + in_x * (f.size.w - trim), y));
  }

  graphics_context_set_fill_color(ctx, l->gap);
  graphics_fill_rect(ctx, GRect(f.origin.x + f.size.w, 0, GAP, bounds.size.h), 0, GCornerNone);
  if (tile & 1)
    graphics_fill_rect(ctx, GRect(f.origin.x - GAP, 0, GAP, bounds.size.h), 0, GCornerNone);
  const int band = (bounds.size.h - 2 * f.size.h);
  graphics_fill_rect(ctx, GRect(0, f.size.h, bounds.size.w, band), 0, GCornerNone);
}
#else
static void draw_shape(GContext *ctx, GRect bounds, GRect f, int tile,
                       TileState state, bool selected) {
  const Look *l = look();
  const int corner = 4;

  if (selected) {
    // An outline, a contrasting line inside it, then the tile.
    graphics_context_set_fill_color(ctx, l->pick);
    graphics_fill_rect(ctx, f, corner, GCornersAll);
    graphics_context_set_fill_color(ctx, l->pick_inner);
    graphics_fill_rect(ctx, grect_inset(f, GEdgeInsets(3)), 2, GCornersAll);
    graphics_context_set_fill_color(ctx, l->bg[state]);
    graphics_fill_rect(ctx, grect_inset(f, GEdgeInsets(INNER)), 1, GCornersAll);
    return;
  }

  graphics_context_set_fill_color(ctx, l->bg[state]);
  graphics_fill_rect(ctx, f, corner, GCornersAll);
  if (gcolor_equal(l->bg[state], l->gap)) {
    // A tile the colour of its surroundings would have no edges at all.
    graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(
        gcolor_equal(l->gap, GColorDarkGray) ? GColorLightGray : GColorDarkGray,
        GColorWhite));
    graphics_draw_round_rect(ctx, f, corner);
  }
}
#endif

static void draw_badge(GContext *ctx, const Device *d, TileState state,
                       GPoint at, int size) {
  const Look *l = look();
  graphics_context_set_fill_color(ctx, l->circle[state]);
  graphics_fill_circle(ctx, GPoint(at.x + size / 2, at.y + size / 2), size / 2);
  const int icon = size * 7 / 10;
  icon_draw(ctx, d, GPoint(at.x + (size - icon) / 2, at.y + (size - icon) / 2),
            icon, l->ink[state]);
}

static void draw_tile(GContext *ctx, GRect bounds, GRect f, int tile, bool selected) {
  if (slot_id(s_page, tile) == 0)
    return;

  const Look *l = look();
  const Device *d = tile_device(tile);
  const TileState state = d ? look_state(d) : TileOff;
  draw_shape(ctx, bounds, f, tile, state, selected);

  Type t = tile_type(theme_tier(bounds));
  const char *name = d ? d->name : "Not on the hub";
  char value[16] = "--";
  if (d)
    device_tile_text(d, value, sizeof(value));

  const bool badge = look_is_hubitat();
  const bool level = d && device_is_on(d) && d->level != LEVEL_NONE &&
                     (d->kind == KindDimmer || d->kind == KindVolume);
  graphics_context_set_text_color(ctx, l->fg[state]);

#if defined(PBL_ROUND)
  // The largest square that fits this quarter, tucked against the centre.
  (void)level;
  const int side = bounds.size.w / 2 * 7071 / 10000 - 2;
  const int x = tile & 1 ? f.origin.x + 2 : f.origin.x + f.size.w - side - 2;
  if (text_height(name, t.name, side, 200) > t.name_line * 2 + 2)
    t.name = t.narrow;
  const int name_h = text_height(name, t.name, side, t.name_line * 2 + 2);
  // The problem band takes the middle of the screen; on the smaller one that
  // leaves room for the words only.
  const bool icon = d && (comm_link_state() != LinkError || theme_tier(bounds) == ScreenLarge);
  const int total = (icon ? t.badge : 0) + name_h + t.state_line;
  int y = tile >> 1 ? f.origin.y + (side - total) / 2 + 2
                    : f.origin.y + f.size.h - side + (side - total) / 2 - 4;

  if (icon) {
    const GPoint at = GPoint(x + (side - t.badge) / 2, y);
    if (badge)
      draw_badge(ctx, d, state, at, t.badge);
    else
      icon_draw(ctx, d, at, t.badge, l->fg[state]);
    y += t.badge;
  }
  y -= 2;
  draw_text(ctx, name, t.name, GRect(x, y, side, name_h + 2), GTextAlignmentCenter);
  y += name_h - 1;
  draw_text(ctx, value, t.state, GRect(x, y, side, t.state_line + 6), GTextAlignmentCenter);
#else
  const GRect in = grect_inset(f, GEdgeInsets(t.pad));
  const int bottom = in.origin.y + in.size.h;
  // Words are ragged on the right, so they may run closer to the edge than the
  // rest of the tile does.
  const int text_w = in.size.w + t.pad - 1;
  if (text_height(name, t.name, text_w, 200) > t.name_line * 2 + 2)
    t.name = t.narrow;
  // Text sits low in its box, so each box starts a little above its ink.
  const int state_y = bottom - t.state_line - t.state_line / 6;

  if (badge) {
    if (d)
      draw_badge(ctx, d, state, in.origin, t.badge);
    if (level) {
      const int bar_h = t.badge / 3;
      const int x = in.origin.x + t.badge + 5;
      draw_bar(ctx, GRect(x, in.origin.y + (t.badge - bar_h) / 2,
                          in.origin.x + in.size.w - x, bar_h), d->level, l->fg[state]);
    }
    const int name_h = text_height(name, t.name, text_w, t.name_line * 2 + 2);
    draw_text(ctx, name, t.name,
              GRect(in.origin.x, state_y - name_h + t.state_line / 9, text_w, name_h + 2),
              GTextAlignmentLeft);
    draw_text(ctx, value, t.state,
              GRect(in.origin.x, state_y, text_w, t.state_line + 6), GTextAlignmentLeft);
    return;
  }

  draw_text(ctx, name, t.name,
            GRect(in.origin.x, in.origin.y - 4, text_w, t.name_line * 2 + 4),
            GTextAlignmentLeft);
  int y = state_y;
  if (level) {
    const int bar_h = t.badge / 4;
    draw_bar(ctx, GRect(in.origin.x, bottom - bar_h, in.size.w, bar_h), d->level,
             l->fg[state]);
    y -= bar_h + 1;
  }
  // The icon goes beside the reading, or above it when the word is too long for
  // that: "Inactive" on a small screen. On a large one smaller type will do.
  const int icon = t.state_line * 4 / 5;
  const int right = in.origin.x + text_w;
  GFont value_font = t.state;
  int x = in.origin.x + (d ? icon + 3 : 0);
  int icon_y = y + t.state_line / 6 + (t.state_line - icon) / 2;
  if (d && text_width(value, value_font) > right - x) {
    if (theme_tier(bounds) == ScreenSmall) {
      x = in.origin.x;
      icon_y = y - icon + 2;
    } else {
      value_font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
      y += 3;   // smaller type, same line as its icon
    }
  }
  const int name_h = text_height(name, t.name, text_w, t.name_line * 2 + 2);
  if (d && icon_y >= in.origin.y + name_h - 2)
    icon_draw(ctx, d, GPoint(in.origin.x, icon_y), icon, l->fg[state]);
  draw_text(ctx, value, value_font, GRect(x, y, right - x, t.state_line + 6),
            GTextAlignmentLeft);
#endif
}

// One dot per page, the menu's included.
static void draw_dots(GContext *ctx, GPoint centre) {
  const int n = tile_pages() + 1;
  const int step = 10;
  const int w = n * step + 6;
  const GRect pill = GRect(centre.x - w / 2, centre.y - 6, w, 12);

  graphics_context_set_fill_color(ctx, look()->dots);
  graphics_fill_rect(ctx, pill, 5, GCornersAll);
  graphics_context_set_fill_color(ctx, look()->dots_ink);
  graphics_context_set_stroke_color(ctx, look()->dots_ink);
  for (int i = 0; i < n; i++) {
    const GPoint at = GPoint(pill.origin.x + 8 + i * step, centre.y);
    if (i == s_page)
      graphics_fill_circle(ctx, at, 3);
    else
      graphics_draw_circle(ctx, at, 3);
  }
}

// A few centred lines, for when there are no tiles to show.
static void draw_message(GContext *ctx, GRect bounds, const char *title,
                         const char *body, const char *foot) {
  const bool small = bounds.size.w < 200;   // the 180 px circle included
  GFont title_font = fonts_get_system_font(small ? FONT_KEY_GOTHIC_24_BOLD
                                                 : FONT_KEY_GOTHIC_28_BOLD);
  GFont body_font = fonts_get_system_font(small ? FONT_KEY_GOTHIC_18
                                                : FONT_KEY_GOTHIC_24);
  GFont foot_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);

  graphics_context_set_fill_color(ctx, look_page());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  const GRect in = grect_inset(bounds, GEdgeInsets(
      0, PBL_IF_ROUND_ELSE(bounds.size.w / 8, 8)));
  // Nearer the middle of a round screen than its first line suggests, so the
  // title may run wider and stay on one line.
  const GRect wide = grect_inset(bounds, GEdgeInsets(
      0, PBL_IF_ROUND_ELSE(bounds.size.w / 14, 8)));
  const int title_h = text_height(title, title_font, wide.size.w, 60);
  const int body_h = text_height(body, body_font, in.size.w, 100);
  const int foot_h = foot ? 24 : 0;
  int y = (bounds.size.h - title_h - body_h - foot_h - 10) / 2 - 4;

  graphics_context_set_text_color(ctx, look_text());
  draw_text(ctx, title, title_font, GRect(wide.origin.x, y, wide.size.w, title_h + 6),
            GTextAlignmentCenter);
  y += title_h + 4;
  draw_text(ctx, body, body_font, GRect(in.origin.x, y, in.size.w, body_h + 6),
            GTextAlignmentCenter);
  y += body_h + 6;
  if (foot)
    draw_text(ctx, foot, foot_font, GRect(in.origin.x, y, in.size.w, 24),
              GTextAlignmentCenter);
}

// ------------------------------------------------------------------- menu ---

static int menu_top(GRect bounds) {
#if defined(PBL_ROUND)
  return bounds.size.h / 9;
#else
  return look_is_hubitat() ? look_bar_height(bounds) : 0;
#endif
}

static GRect menu_row_frame(GRect bounds, int row) {
  const int top = menu_top(bounds);
  const int foot = PBL_IF_ROUND_ELSE(top, 0);
  const int h = (bounds.size.h - top - foot) / MENU_ROWS;
  return GRect(0, top + row * h, bounds.size.w, h);
}

static void draw_menu(GContext *ctx, GRect bounds) {
  const bool small = menu_row_frame(bounds, 0).size.h < 44;
  GFont title_font = fonts_get_system_font(small ? FONT_KEY_GOTHIC_18_BOLD
                                                 : FONT_KEY_GOTHIC_24_BOLD);
  GFont value_font = fonts_get_system_font(small ? FONT_KEY_GOTHIC_14
                                                 : FONT_KEY_GOTHIC_18);
  const int title_line = small ? 18 : 24;
  const int value_line = small ? 14 : 18;

  graphics_context_set_fill_color(ctx, look_page());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
#if !defined(PBL_ROUND)
  if (look_is_hubitat())
    look_draw_bar(ctx, bounds, "Hubitat Control");
#endif

  for (int row = 0; row < MENU_ROWS; row++) {
    char count[16];
    const char *title = "";
    const char *value = "";
    switch (row) {
      case RowDevices:
        title = "All Devices";
        snprintf(count, sizeof(count), "%d found", devices_count());
        value = devices_count() ? count : "None yet";
        break;
      case RowRefresh:
        title = "Refresh Devices";
        value = "Read the hub again";
        break;
      case RowMode:
        title = "Connection";
        value = comm_mode() == MODE_CLOUD ? "Cloud"
              : comm_cloud_available() ? "Local" : "Local only";
        break;
      default:
        title = "Status";
        value = comm_status_text();
        break;
    }

    const GRect f = menu_row_frame(bounds, row);
    const bool selected = row == s_sel;
    if (selected) {
      graphics_context_set_fill_color(ctx, look_accent());
      graphics_fill_rect(ctx, f, 0, GCornerNone);
    }
    graphics_context_set_text_color(ctx, selected ? look_on_accent() : look_text());

    // The outer rows of a round screen are narrower than the middle ones.
    const int inset = PBL_IF_ROUND_ELSE(
        row == 0 || row == MENU_ROWS - 1 ? bounds.size.w / 5 : bounds.size.w / 12, 8);
    const GTextAlignment align = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft);
    const int y = f.origin.y + (f.size.h - title_line - value_line) / 2 - title_line / 4;
    draw_text(ctx, title, title_font,
              GRect(inset, y, bounds.size.w - 2 * inset, title_line + 6), align);
    draw_text(ctx, value, value_font,
              GRect(inset, y + title_line, bounds.size.w - 2 * inset, value_line + 6), align);
  }
}

static void update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const bool error = comm_link_state() == LinkError;

  if (on_menu()) {
    draw_menu(ctx, bounds);
    return;
  }

  if (!s_slots) {
    draw_message(ctx, bounds, "Choose your tiles",
                 "Open this app's settings on your phone",
                 "Select: all devices");
    return;
  }

  if (devices_count() == 0) {
    draw_message(ctx, bounds, error ? "Not available" : "Loading...",
                 comm_status_text(), error ? "Select: try again" : NULL);
    return;
  }

  graphics_context_set_fill_color(ctx, look()->gap);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  const Plan p = plan_page(bounds);
  // The highlighted one goes first: on round its outline is drawn as a wedge
  // that is then cut back, and must not cut into its neighbours.
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < PER_PAGE; i++) {
      const bool selected = s_show_sel && i == s_sel;
      if (selected == (pass == 0))
        draw_tile(ctx, bounds, tile_frame(&p, i), i, selected);
    }

  if (error) {
    graphics_context_set_fill_color(ctx, look_page());
    graphics_fill_rect(ctx, p.notice, 0, GCornerNone);
    graphics_context_set_text_color(ctx, look_text());
    const bool small = theme_tier(bounds) == ScreenSmall;
    draw_text(ctx, comm_status_text(),
              fonts_get_system_font(small ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_18_BOLD),
              GRect(p.notice.origin.x + 4, p.notice.origin.y - 1,
                    p.notice.size.w - 8, p.notice.size.h + 4), GTextAlignmentCenter);
  }
  // On round the problem text has the middle of the screen.
  if (PBL_IF_RECT_ELSE(true, !error))
    draw_dots(ctx, GPoint(bounds.size.w / 2,
                          p.grid.origin.y + p.grid.size.h / 2));
}

// ------------------------------------------------------------------ touch ---

#if defined(PBL_TOUCH)
// Read as raw touches rather than through the gesture recognizers: those can
// crash firmware older than 4.33.2, and have no press-and-hold.
#define TAP_SLOP 14
#define SWIPE_MIN 36

static GPoint s_touch_start;
static bool s_touching;
static bool s_moved;
static AppTimer *s_hold_timer;

static int hit(GPoint at) {
  const GRect bounds = layer_get_bounds(s_layer);
  if (on_menu()) {
    for (int row = 0; row < MENU_ROWS; row++) {
      const GRect f = menu_row_frame(bounds, row);
      if (grect_contains_point(&f, &at))
        return row;
    }
    return -1;
  }
  if (!s_slots || devices_count() == 0)
    return 0;

  const Plan p = plan_page(bounds);
  for (int i = 0; i < PER_PAGE; i++) {
    const GRect f = tile_frame(&p, i);
    if (slot_id(s_page, i) && grect_contains_point(&f, &at))
      return i;
  }
  return -1;
}

static void cancel_hold(void) {
  if (s_hold_timer) {
    app_timer_cancel(s_hold_timer);
    s_hold_timer = NULL;
  }
}

static void held(void *data) {
  s_hold_timer = NULL;
  s_touching = false;   // whatever the finger does next is not a tap
  if (on_menu() || !s_slots)
    return;
  const int tile = hit(s_touch_start);
  if (tile >= 0 && tile_device(tile)) {
    vibes_short_pulse();
    open_controls(tile);
  }
}

static void touch_handler(const TouchEvent *event, void *context) {
  const int dx = event->x - s_touch_start.x;
  const int dy = event->y - s_touch_start.y;

  switch (event->type) {
    case TouchEvent_Touchdown:
      idle_poke();
      s_touch_start = GPoint(event->x, event->y);
      s_touching = true;
      s_moved = false;
      cancel_hold();
      s_hold_timer = app_timer_register(HOLD_MS, held, NULL);
      break;

    case TouchEvent_PositionUpdate:
      if (s_touching && !s_moved && (abs(dx) > TAP_SLOP || abs(dy) > TAP_SLOP)) {
        s_moved = true;
        cancel_hold();
      }
      break;

    case TouchEvent_Liftoff:
      cancel_hold();
      if (!s_touching)
        break;
      s_touching = false;
      if (abs(dx) >= SWIPE_MIN && abs(dx) > abs(dy)) {
        turn_page(dx < 0 ? 1 : -1);
      } else if (!s_moved && abs(dx) <= TAP_SLOP && abs(dy) <= TAP_SLOP) {
        const int index = hit(s_touch_start);
        if (index >= 0) {
          s_show_sel = false;
          s_sel = index;
          act(index);
        }
      }
      break;
  }
}
#endif

// ----------------------------------------------------------------- window ---

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, update_proc);
  layer_add_child(root, s_layer);
}

static void window_unload(Window *window) {
  layer_destroy(s_layer);
  s_layer = NULL;
}

// Coming back from a device is activity too.
static void window_appear(Window *window) {
  idle_poke();
#if defined(PBL_TOUCH)
  // Only while this window is in front: the sensor draws power, and the device
  // list relies on the system's own touch handling.
  touch_begin(touch_handler);
#endif
}

static void window_disappear(Window *window) {
#if defined(PBL_TOUCH)
  cancel_hold();
  s_touching = false;
  touch_end(touch_handler);
#endif
}

void tiles_push(void) {
  if (!s_window) {
    s_window = window_create();
    window_set_background_color(s_window, look()->gap);
    window_set_click_config_provider(s_window, click_config);
    window_set_window_handlers(s_window, (WindowHandlers){
      .load = window_load,
      .appear = window_appear,
      .disappear = window_disappear,
      .unload = window_unload
    });
#if defined(PBL_TOUCH)
    window_set_touch_bridge_disabled(s_window, true);
#endif
  }

  select_first(0, 1);
  window_stack_push(s_window, true);
}

void tiles_reload(void) {
  redraw();
}

void tiles_deinit(void) {
  if (s_window) {
    window_destroy(s_window);
    s_window = NULL;
  }
}
