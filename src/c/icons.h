// Device icons, drawn as lines so one set serves every screen size and colour.

#pragma once

#include <pebble.h>

#include "devices.h"

// Draws the icon for this device in a size x size square at origin.
void icon_draw(GContext *ctx, const Device *d, GPoint origin, int size,
               GColor color);
