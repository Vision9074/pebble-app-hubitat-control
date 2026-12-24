// The control screen for a single device: select toggles, up/down move a
// dimmer, volume or shade position.

#pragma once

#include <pebble.h>

#include "devices.h"

void device_window_push(int32_t device_id);

// What one press of a tile, or a hold in the list, does: switch the device over
// at once, or open its controls where switching blind would be unwise.
void device_quick_action(Device *d);

void device_window_states_updated(void);
void device_window_deinit(void);
