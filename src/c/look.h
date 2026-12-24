// The two themes as the watch sees them. The phone works out every colour and
// sends the finished set; it is remembered, so the next launch starts in the
// right clothes before the phone has said a word.

#pragma once

#include <pebble.h>

#include "devices.h"

typedef enum {
  TileOn = 0,
  TileSpeaker,
  TileOpen,    // open or unlocked
  TileOff,     // off, closed or locked
  TileSensor,
  TILE_STATES
} TileState;

typedef struct {
  GColor bg[TILE_STATES];
  GColor fg[TILE_STATES];
  GColor circle[TILE_STATES];  // Hubitat theme only: the disc behind the icon
  GColor ink[TILE_STATES];     // the icon itself
  GColor gap;
  GColor pick;                 // outline of the highlighted tile
  GColor pick_inner;
  GColor dots;                 // page marker and title bars
  GColor dots_ink;
} Look;

void look_init(void);

// Takes the phone's string: "H" or "G", then two hex digits per colour, ending
// at '|' or the end. Returns false, changing nothing, if it does not add up.
bool look_parse(const char *text);

const Look *look(void);
bool look_is_hubitat(void);
TileState look_state(const Device *d);

// Plain page colours for the screens that are not tiles.
GColor look_page(void);
GColor look_text(void);
GColor look_dim(void);
// The theme's main colour, guaranteed to differ from the page behind it, and
// black or white to go on top of it.
GColor look_accent(void);
GColor look_on_accent(void);

// The title bar across the top of the other screens.
int look_bar_height(GRect bounds);
void look_draw_bar(GContext *ctx, GRect bounds, const char *title);
