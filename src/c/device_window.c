#include "device_window.h"

#include <string.h>

#include "comm.h"
#include "devices.h"
#include "idle.h"
#include "look.h"
#include "theme.h"
#include "touch.h"

// Held up/down moves the level in steps this far apart.
#define REPEAT_MS 130

// A held button would otherwise fire a request per step; the level is sent once
// the user stops moving it.
#define SEND_DELAY_MS 450

// How old the table's readings must be before opening a device re-reads it.
#define STATE_FRESH_SECONDS 20

static Window *s_window;
static Layer *s_layer;
static int32_t s_device_id;

static AppTimer *s_send_timer;
static bool s_level_dirty;

static GPath *s_tri_up;
static GPath *s_tri_down;

static const GPathInfo TRI_UP_INFO = {
  .num_points = 3,
  .points = (GPoint[]){{-4, 3}, {4, 3}, {0, -4}}
};

static const GPathInfo TRI_DOWN_INFO = {
  .num_points = 3,
  .points = (GPoint[]){{-4, -3}, {4, -3}, {0, 4}}
};

static Device *current(void) {
  return device_by_id(s_device_id);
}

// ----------------------------------------------------------- quick action ---

void device_quick_action(Device *d) {
  if (d->kind == KindSensor) {
    comm_request_device(d->id);
    return;
  }

  // Unlocking a door or opening a garage is the one thing here with a physical
  // consequence, and a brushed sleeve is enough to press a tile. Unless the user
  // has opted in, send them to the device instead of acting - the press still
  // does something useful, just nothing irreversible.
  const bool guarded = (d->kind == KindLock || d->kind == KindDoor) &&
                       !comm_quick_lock_allowed();
  // Without a reading there is no telling which way to switch it either.
  const bool unknown = d->kind != KindButton && d->value == ValUnknown;
  if (guarded || unknown) {
    device_window_push(d->id);
    return;
  }

  if (d->kind == KindButton) {
    comm_send_command(d->id, "push", 0);
  } else {
    const bool on = device_is_on(d);
    comm_send_command(d->id, on ? "off" : "on", 0);
    d->value = on ? device_off_value(d) : device_on_value(d);
  }

  vibes_short_pulse();
}

// ------------------------------------------------------------------ level ---

static void send_level(void *data) {
  s_send_timer = NULL;
  s_level_dirty = false;
  devices_hold(0);

  Device *d = current();
  if (d)
    comm_send_command(d->id, "level", d->level);
}

static void schedule_level_send(void) {
  s_level_dirty = true;
  devices_hold(s_device_id);
  if (s_send_timer)
    app_timer_reschedule(s_send_timer, SEND_DELAY_MS);
  else
    s_send_timer = app_timer_register(SEND_DELAY_MS, send_level, NULL);
}

static void adjust_level(Device *d, int delta) {
  int level = (d->level == LEVEL_NONE) ? 0 : d->level;
  level += delta;
  if (level < 0)
    level = 0;
  if (level > 100)
    level = 100;

  if ((uint8_t)level == d->level)
    return;

  d->level = (uint8_t)level;
  // Hubitat turns a dimmer on when it is given a level, so the local view
  // follows suit rather than waiting for the hub to answer.
  d->value = level > 0 ? device_on_value(d) : device_off_value(d);

  schedule_level_send();
  layer_mark_dirty(s_layer);
}

// ----------------------------------------------------------------- clicks ---

static void set_switched(Device *d, bool on) {
  // A level still waiting to go would arrive after this and undo it: giving a
  // dimmer a level switches it on.
  if (s_level_dirty) {
    app_timer_cancel(s_send_timer);
    s_send_timer = NULL;
    s_level_dirty = false;
    devices_hold(0);
  }

  comm_send_command(d->id, on ? "on" : "off", 0);
  d->value = on ? device_on_value(d) : device_off_value(d);
  layer_mark_dirty(s_layer);
}

static void act(void) {
  Device *d = current();
  if (!d)
    return;

  if (d->kind == KindSensor) {
    comm_request_device(d->id);
    return;
  }

  if (d->kind == KindButton) {
    comm_send_command(d->id, "push", 0);
    vibes_short_pulse();
    return;
  }

  set_switched(d, !device_is_on(d));
}

// dir is 1 for up and -1 for down.
static void nudge(int dir) {
  Device *d = current();
  if (!d)
    return;

  if (device_has_level(d))
    adjust_level(d, dir * comm_step());
  else if (device_is_controllable(d) && d->kind != KindButton)
    set_switched(d, dir > 0);
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  idle_poke();
  act();
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  idle_poke();
  nudge(1);
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  idle_poke();
  nudge(-1);
}

static void click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_repeating_click_subscribe(BUTTON_ID_UP, REPEAT_MS, up_click);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, REPEAT_MS, down_click);
}

// ------------------------------------------------------------------- draw ---

// The parts of the screen, shared by drawing and by touch. A touch watch gets
// buttons to press; the others get marks beside the physical ones.
typedef struct {
  GRect head;
  GRect body;
  GRect minus;
  GRect main;
  GRect plus;
} Plan;

static Plan plan_screen(GRect b, const Device *d) {
  Plan p = {.minus = GRectZero, .main = GRectZero, .plus = GRectZero};

#if defined(PBL_ROUND)
  p.head = GRect(0, 0, b.size.w, b.size.h * 3 / 10);
  const int side = b.size.w / 8;
  int foot = b.size.h / 8;
#else
  p.head = GRect(0, 0, b.size.w, look_bar_height(b));
  const int side = 10;
  int foot = 6;
#endif

#if defined(PBL_TOUCH)
  const int h = 48;
  const int y = PBL_IF_ROUND_ELSE(b.size.h * 63 / 100, b.size.h - h - 8);
  foot = b.size.h - y;
  if (device_has_level(d)) {
    p.minus = GRect(side, y, h, h);
    p.plus = GRect(b.size.w - side - h, y, h, h);
    p.main = GRect(side + h + 6, y, b.size.w - 2 * (side + h + 6), h);
  } else {
    const int inset = PBL_IF_ROUND_ELSE(b.size.w / 4, side);
    p.main = GRect(inset, y, b.size.w - 2 * inset, h);
  }
  const int right = side;
#else
  const int right = PBL_IF_ROUND_ELSE(side, 22);   // clear of the marks
#endif

  p.body = GRect(side, p.head.size.h, b.size.w - side - right,
                 b.size.h - p.head.size.h - foot);
  return p;
}

static void draw_text(GContext *ctx, const char *text, GFont font, GRect box) {
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
}

#if defined(PBL_TOUCH)
static const char *action_text(const Device *d) {
  switch (d->kind) {
    case KindSensor: return "Refresh";
    case KindButton: return "Press";
    case KindLock: return device_is_on(d) ? "Unlock" : "Lock";
    case KindDoor:
    case KindShade: return device_is_on(d) ? "Close" : "Open";
    default: return device_is_on(d) ? "Turn off" : "Turn on";
  }
}

static void draw_button(GContext *ctx, GRect r, GColor fill) {
  graphics_context_set_fill_color(ctx, fill);
  graphics_fill_rect(ctx, r, 8, GCornersAll);
}

static void draw_controls(GContext *ctx, const Plan *p, const Device *d) {
  draw_button(ctx, p->main, look_accent());
  graphics_context_set_text_color(ctx, look_on_accent());
  draw_text(ctx, action_text(d), fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
            GRect(p->main.origin.x, p->main.origin.y + p->main.size.h / 2 - 18,
                  p->main.size.w, 30));

  if (!device_has_level(d))
    return;

  draw_button(ctx, p->minus, look_accent());
  draw_button(ctx, p->plus, look_accent());
  graphics_context_set_fill_color(ctx, look_on_accent());
  const GPoint m = grect_center_point(&p->minus);
  const GPoint n = grect_center_point(&p->plus);
  graphics_fill_rect(ctx, GRect(m.x - 9, m.y - 2, 18, 4), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(n.x - 9, n.y - 2, 18, 4), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(n.x - 2, n.y - 9, 4, 18), 0, GCornerNone);
}
#else
// On a round screen the marks have to follow the glass in from the edge, and by
// more on a larger circle.
static void draw_controls(GContext *ctx, GRect bounds, const Device *d) {
  const int x = PBL_IF_ROUND_ELSE(bounds.size.w - bounds.size.w / 12 - 6,
                                  bounds.size.w - 11);

  graphics_context_set_fill_color(ctx, look_accent());
  if (device_is_controllable(d) && d->kind != KindButton) {
    gpath_move_to(s_tri_up, GPoint(x, bounds.size.h * 34 / 100));
    gpath_draw_filled(ctx, s_tri_up);
    gpath_move_to(s_tri_down, GPoint(x, bounds.size.h * 72 / 100));
    gpath_draw_filled(ctx, s_tri_down);
  }
  graphics_fill_circle(ctx, GPoint(x, bounds.size.h * 53 / 100), 4);
}
#endif

// Hubitat keeps a dimmer's level when it is switched off, so the bar still has
// a length to show. Draining its colour keeps the headline word and the bar
// telling the same story.
static void draw_level_bar(GContext *ctx, GRect frame, int level, bool on) {
  graphics_context_set_stroke_color(ctx, look_text());
  graphics_draw_rect(ctx, frame);

#if !defined(PBL_COLOR)
  // Black and white has no dimmed tone to fall back on, so an off device gets
  // a hollow bar instead. The caption underneath still reports the level.
  if (!on)
    return;
#endif

  GRect fill = grect_inset(frame, GEdgeInsets(1));
  fill.size.w = fill.size.w * level / 100;
  graphics_context_set_fill_color(ctx, on ? look_accent() : look_dim());
  graphics_fill_rect(ctx, fill, 0, GCornerNone);
}

static void draw_head(GContext *ctx, GRect bounds, GRect head, const char *name) {
#if defined(PBL_ROUND)
  const bool large = theme_tier(bounds) == ScreenLarge;
  GFont font = fonts_get_system_font(large ? FONT_KEY_GOTHIC_24_BOLD
                                           : FONT_KEY_GOTHIC_18_BOLD);
  graphics_context_set_fill_color(ctx, look()->dots);
  graphics_fill_rect(ctx, head, 0, GCornerNone);
  graphics_context_set_text_color(ctx, look()->dots_ink);

  // Two lines only fit where the circle has opened out enough, near the foot of
  // the cap; one line sits lower still.
  const int w = bounds.size.w * 11 / 20;
  const int line = large ? 24 : 18;
  const GSize size = graphics_text_layout_get_content_size(
      name, font, GRect(0, 0, w, line * 2 + 2),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
  draw_text(ctx, name, font, GRect((bounds.size.w - w) / 2,
                                   head.size.h - size.h - line / 3 - 1, w, size.h + 4));
#else
  look_draw_bar(ctx, bounds, name);
#endif
}

static void update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const bool small = theme_tier(bounds) == ScreenSmall;

  graphics_context_set_fill_color(ctx, look_page());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  const Device *d = current();
  if (!d) {
    graphics_context_set_text_color(ctx, look_text());
    draw_text(ctx, "Device gone", fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
              GRect(0, bounds.size.h / 2 - 18, bounds.size.w, 30));
    return;
  }

  const Plan p = plan_screen(bounds, d);
  draw_head(ctx, bounds, p.head, d->name);

  // A lit dimmer's headline is its level; everything else has a word for it.
  char value[16];
  device_tile_text(d, value, sizeof(value));

  // A thermostat's or meter's reading can be a long word, so it gets less type.
  const bool large_type = strlen(value) <= 8;
  GFont value_font = fonts_get_system_font(
      !large_type ? FONT_KEY_GOTHIC_24_BOLD :
      small ? FONT_KEY_GOTHIC_28_BOLD : FONT_KEY_BITHAM_30_BLACK);
  GFont caption_font = fonts_get_system_font(small ? FONT_KEY_GOTHIC_14_BOLD
                                                   : FONT_KEY_GOTHIC_18_BOLD);
  const int value_h = small ? 28 : 32;
  const int caption_h = small ? 14 : 18;
  const int bar_h = small ? 11 : 14;

  const bool levelled = device_has_level(d) && d->level != LEVEL_NONE;
  char caption[24];
  if (levelled && !(device_is_on(d) && d->kind != KindShade))
    snprintf(caption, sizeof(caption), "%s at %d%%", device_kind_name(d), d->level);
  else
    snprintf(caption, sizeof(caption), "%s", device_kind_name(d));

  // Shared out evenly, so a tall screen does not leave everything at the top.
  const int used = value_h + caption_h + (levelled ? bar_h : 0);
  int gap = (p.body.size.h - used) / (levelled ? 4 : 3);
  if (gap < 2)
    gap = 2;

  int y = p.body.origin.y + gap;
  graphics_context_set_text_color(ctx, look_text());
  draw_text(ctx, value, value_font,
            GRect(p.body.origin.x, y - value_h / 5, p.body.size.w, value_h + 8));
  y += value_h + gap;

  if (levelled) {
    draw_level_bar(ctx, GRect(p.body.origin.x, y, p.body.size.w, bar_h),
                   d->level, device_is_on(d));
    y += bar_h + gap;
  }

  graphics_context_set_text_color(ctx, look_dim());
  draw_text(ctx, caption, caption_font,
            GRect(p.body.origin.x, y - caption_h / 4, p.body.size.w, caption_h + 5));

#if defined(PBL_TOUCH)
  draw_controls(ctx, &p, d);
#else
  draw_controls(ctx, bounds, d);
#endif
}

// ------------------------------------------------------------------ touch ---

#if defined(PBL_TOUCH)
#define REPEAT_DELAY_MS 400
#define SWIPE_MIN 36

static AppTimer *s_repeat_timer;
static int s_repeat_dir;
static GPoint s_touch_start;

static void stop_repeat(void) {
  s_repeat_dir = 0;
  if (s_repeat_timer) {
    app_timer_cancel(s_repeat_timer);
    s_repeat_timer = NULL;
  }
}

static void repeat(void *data) {
  s_repeat_timer = NULL;
  idle_poke();
  nudge(s_repeat_dir);
  s_repeat_timer = app_timer_register(REPEAT_MS, repeat, NULL);
}

static void touch_handler(const TouchEvent *event, void *context) {
  const Device *d = current();
  if (!d || !s_layer)
    return;

  const Plan p = plan_screen(layer_get_bounds(s_layer), d);
  const GPoint at = GPoint(event->x, event->y);

  switch (event->type) {
    case TouchEvent_Touchdown:
      idle_poke();
      stop_repeat();
      s_touch_start = at;
      // Level buttons answer at once and keep going while held.
      if (grect_contains_point(&p.minus, &at))
        s_repeat_dir = -1;
      else if (grect_contains_point(&p.plus, &at))
        s_repeat_dir = 1;
      if (s_repeat_dir) {
        nudge(s_repeat_dir);
        s_repeat_timer = app_timer_register(REPEAT_DELAY_MS, repeat, NULL);
      }
      break;

    case TouchEvent_Liftoff: {
      const bool was_level = s_repeat_dir != 0;
      stop_repeat();
      if (was_level)
        break;
      if (at.x - s_touch_start.x >= SWIPE_MIN)
        window_stack_pop(true);   // swipe right is Back everywhere on the watch
      else if (grect_contains_point(&p.main, &s_touch_start) &&
               grect_contains_point(&p.main, &at))
        act();
      break;
    }

    default:
      break;
  }
}
#endif

// ----------------------------------------------------------------- window ---

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);

  s_tri_up = gpath_create(&TRI_UP_INFO);
  s_tri_down = gpath_create(&TRI_DOWN_INFO);

  s_layer = layer_create(bounds);
  layer_set_update_proc(s_layer, update_proc);
  layer_add_child(root, s_layer);

  // The launch refresh usually landed moments ago, so re-reading this device
  // over the phone's radio would buy nothing. Only bother once it is stale.
  const int age = devices_state_age();
  if (age < 0 || age > STATE_FRESH_SECONDS)
    comm_request_device(s_device_id);
}

static void window_appear(Window *window) {
  idle_poke();
#if defined(PBL_TOUCH)
  touch_begin(touch_handler);
#endif
}

static void window_disappear(Window *window) {
#if defined(PBL_TOUCH)
  stop_repeat();
  touch_end(touch_handler);
#endif
}

static void window_unload(Window *window) {
  // A level nudged but not yet sent would otherwise be lost on the way out.
  if (s_level_dirty) {
    if (s_send_timer) {
      app_timer_cancel(s_send_timer);
      s_send_timer = NULL;
    }
    send_level(NULL);
  }

  layer_destroy(s_layer);
  s_layer = NULL;
  gpath_destroy(s_tri_up);
  gpath_destroy(s_tri_down);
  s_tri_up = NULL;
  s_tri_down = NULL;
}

// The Window itself outlives each visit - destroying it from inside its own
// unload handler is not safe. main.c tears it down at exit instead.
void device_window_push(int32_t device_id) {
  s_device_id = device_id;
  s_level_dirty = false;

  if (!s_window) {
    s_window = window_create();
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

  window_set_background_color(s_window, look_page());
  window_stack_push(s_window, true);
}

void device_window_deinit(void) {
  if (s_window) {
    window_destroy(s_window);
    s_window = NULL;
  }
}

void device_window_states_updated(void) {
  // A pending local change is newer than anything the hub just reported.
  if (s_layer && !s_level_dirty)
    layer_mark_dirty(s_layer);
}
