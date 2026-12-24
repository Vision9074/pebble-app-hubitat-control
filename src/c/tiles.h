// The home screen: up to four pages of four device tiles, then the menu as the
// last page.

#pragma once

#include <pebble.h>

void tiles_push(void);
void tiles_deinit(void);

// Reads back the home screen the phone last described. Call before tiles_push.
void tiles_init(void);
// Takes the phone's description of the home screen - see homePayload() in
// index.js - and remembers it for next time.
void tiles_configure(const char *text);

// Something on screen may have changed: readings, the device list or the link.
void tiles_reload(void);
