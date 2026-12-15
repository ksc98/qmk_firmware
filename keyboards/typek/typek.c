/* Copyright 2023 Gondolindrim <gondolindrim@acheronproject.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "quantum.h"

/* RGB indicators: by default, they are numbered (when looking from above) INDICATOR_R, INDICATOR_C, INDICATOR_L
*/

// Declaring a type indicator_config that stores color and enabled state
typedef struct _indicator_config_t {
// H, S, V store the color values; func stores the function (caps lock, scroll, num, layer indication); index stores the RGB LED index; and enabled stores the enabled state
        uint8_t h;
        uint8_t s;
        uint8_t v;
        uint8_t func ;
        uint8_t index ;
        bool enabled;
} indicator_config ;

#define INDICATOR_NUMBER 3

/* List of functions:
    0x00 NONE
    0x01 CAPS LOCK
    0x02 NUM LOCK
    0x03 SCROLL LOCK
    0x04 LAYER 0
    0x05 LAYER 1
    0x06 LAYER 2
    0x07 LAYER 3
    0x08 LAYER 4
    0x09 LAYER 5
    0x0A LAYER 6
    0x0B LAYER 7
*/

bool func_switch(uint8_t func, layer_state_t state) {
    switch (func)
    {
        case 0x00:
        {
           return false;
           break;
        }
        case 0x01: // If indicator is set as caps lock
        {
            if (host_keyboard_led_state().caps_lock) return true;
            break;
        }
        case 0x02: // If indicator is set as num lock
        {
            if (host_keyboard_led_state().num_lock) return true;
            break;
        }
        case 0x03: // If indicator is set as scroll lock
        {
            if (host_keyboard_led_state().scroll_lock) return true;
            break;
        }
        case 0x04: // If indicator is set as layer 0
        case 0x05:
        case 0x06:
        case 0x07:
        case 0x08:
        case 0x09:
        case 0x0A:
        case 0x0B:
        {
            if ( layer_state_cmp(state, (int)(func) - 4) ) return true;
            break;
        }
        default:
        {
            return false;
        }
    }
    return false;
}

// Here the indicators functions themselves are programmed.
bool set_indicator(indicator_config indicator, layer_state_t state) {
    if (!indicator.enabled) return false;
    return func_switch(indicator.func & 0x0F, state) | func_switch( (indicator.func & 0xF0) >> 4, state);
}

static indicator_config indicators[INDICATOR_NUMBER];
static RGB indicator_rgb[INDICATOR_NUMBER];
_Static_assert(sizeof(indicators) == EECONFIG_KB_DATA_SIZE, "Mismatch in keyboard indicators stored data");

// Initializing persistent memory configuration: default values are declared and stored in PMEM
void eeconfig_init_kb(void) {
    // INDICATOR 0: RIGHT INDICATOR
    indicators[0].h = 213;
    indicators[0].s = 255;
    indicators[0].v = 89;
    indicators[0].func = 0x54;
    indicators[0].index = 0;
    indicators[0].enabled = true;

    // INDICATOR 1: MIDDLE INDICATOR
    indicators[1].h = 0;
    indicators[1].s = 255;
    indicators[1].v = 255;
    indicators[1].func = 0x54;
    indicators[1].index = 1;
    indicators[1].enabled = true;

    // INDICATOR 2: LEFT INDICATOR
    indicators[2].h = 0;
    indicators[2].s = 255;
    indicators[2].v = 84;
    indicators[2].func = 0x54;
    indicators[2].index = 2;
    indicators[2].enabled = true;

    // Write default value to EEPROM now
    eeconfig_update_kb_datablock(&indicators, 0, sizeof(indicators));

    eeconfig_init_user();
}

// INDICATOR CALLBACK ------------------------------------------------------------------------------
// Takes the layer state explicitly: callbacks from layer_state_set_kb run before
// the global layer_state is updated, so that path must pass the new state.
bool indicators_callback_state(layer_state_t state) {

    // Basic functioning: for each indicator, set_indicator is used to decide if the current indicator should be lit or off.
    indicator_config* current_indicator_p ;
    int index ;
    RGB color;
    for (index = 0 ; index < INDICATOR_NUMBER ; index++) {
        current_indicator_p = &indicators[index] ;
        // Special handling for indicators when layer 2 or 3 is active
        bool should_light = set_indicator(*(current_indicator_p), state) ||
                           (current_indicator_p->index == 0 && layer_state_cmp(state, 3)) ||
                           // Keep left and middle indicators on when layer 3 is active
                           ((current_indicator_p->index == 1 || current_indicator_p->index == 2) &&
                            layer_state_cmp(state, 3)) ||
                           // Keep all indicators on when layer 2 is active
                           layer_state_cmp(state, 2);
        if (should_light){
            uint8_t h = current_indicator_p -> h;

            // For all indicators, change color based on active layer
            if (layer_state_cmp(state, 3) && current_indicator_p -> index == 0) {
                h = 213; // Magenta for layer 3 (rightmost indicator only)
            } else if (layer_state_cmp(state, 2)) {
                h = 200; // Purple for layer 2 (all indicators)
            } else if (layer_state_cmp(state, 1)) {
                h = 170; // Blue for layer 1 (all indicators)
            } else {
                h = 0; // Red for layer 0 (all indicators)
            }

	    color = hsv_to_rgb((HSV){ h, current_indicator_p -> s, current_indicator_p -> v});
        } else {
            color = (RGB){0};
        }
        uint8_t led = current_indicator_p->index;
        if (led < INDICATOR_NUMBER) {
            indicator_rgb[led] = color;
            rgblight_setrgb_at(color.r, color.g, color.b, led);
        }
    }
    return true;
}

bool indicators_callback(void) {
    return indicators_callback_state(layer_state);
}

// This function gets called when caps, num, scroll change
bool led_update_kb(led_t led_state) {
    bool res = led_update_user(led_state);
    if (res) {
        indicators_callback();
    }
    return res;
}

// This function is called when layers change
layer_state_t layer_state_set_kb(layer_state_t state) {
    state = layer_state_set_user(state);
    // Only the three indicators follow layers. Leave underglow settings intact.
    indicators_callback_state(state);
    return state;
}

// At the keyboard start, retrieves PMEM stored configs and runs indicator_callback
void keyboard_post_init_kb(void) {
    eeconfig_read_kb_datablock(&indicators, 0, sizeof(indicators));
    rgblight_set_effect_range(3,66);
    indicators_callback();

    keyboard_post_init_user();
}

#ifdef OS_DETECTION_ENABLE
bool process_detected_host_os_kb(os_variant_t detected_os) {
    if (!process_detected_host_os_user(detected_os)) {
        return false;
    }
    switch (detected_os) {
        case OS_MACOS:
        case OS_IOS:
        case OS_LINUX:
            // Clear Windows without disturbing Fn or other active layers.
            layer_state_set((layer_state | 1u) & ~(1u << 1));
            break;
        case OS_WINDOWS:
            layer_on(1);
            break;
        case OS_UNSURE:
            break;
    }

    return true;
}
#endif // OS_DETECTION_ENABLE

// VIA CONFIGURATION -------------------------------------------------------------------------------
#ifdef VIA_ENABLE
// VIA assigns five consecutive IDs to each indicator, starting at 1.
enum indicator_field { IND_ENABLED, IND_BRIGHTNESS, IND_COLOR, IND_FUNC1, IND_FUNC2, IND_FIELD_COUNT };

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (!length) {
        return;
    }
    if (length < 2 || data[1] != id_custom_channel) {
        data[0] = id_unhandled;
        return;
    }
    if (data[0] == id_custom_save) {
        eeconfig_update_kb_datablock(&indicators, 0, sizeof(indicators));
        return;
    }

    // [command, channel, value ID, value, optional saturation]
    bool set = data[0] == id_custom_set_value;
    if ((!set && data[0] != id_custom_get_value) || length < 4 || data[2] == 0 || data[2] > INDICATOR_NUMBER * IND_FIELD_COUNT) {
        data[0] = id_unhandled;
        return;
    }

    uint8_t           id  = data[2] - 1;
    indicator_config *ind = &indicators[id / IND_FIELD_COUNT];
    switch (id % IND_FIELD_COUNT) {
        case IND_ENABLED:
            if (set) ind->enabled = data[3];
            else data[3] = ind->enabled;
            break;
        case IND_BRIGHTNESS:
            if (set) ind->v = data[3];
            else data[3] = ind->v;
            break;
        case IND_COLOR:
            if (length < 5) {
                data[0] = id_unhandled;
                return;
            }
            if (set) {
                ind->h = data[3];
                ind->s = data[4];
            } else {
                data[3] = ind->h;
                data[4] = ind->s;
            }
            break;
        case IND_FUNC1:
            if (set) ind->func = (ind->func & 0xF0) | (data[3] & 0x0F);
            else data[3] = ind->func & 0x0F;
            break;
        case IND_FUNC2:
            if (set) ind->func = (ind->func & 0x0F) | (data[3] << 4);
            else data[3] = ind->func >> 4;
            break;
    }
    if (set) {
        indicators_callback();
    }
}

// Aggregate physical presses before tap-hold resolution. No event stream or EEPROM writes.
#include "raw_hid.h"
#include <string.h>

#define HEAT_KEYS (MATRIX_ROWS * MATRIX_COLS)
#define HEAT_PAGE 6
static uint32_t presses[HEAT_KEYS];
static uint32_t total_presses;

bool pre_process_record_kb(uint16_t keycode, keyrecord_t *record) {
    keypos_t pos = record->event.key;
    if (record->event.pressed && IS_KEYEVENT(record->event) && pos.row < MATRIX_ROWS && pos.col < MATRIX_COLS) {
        presses[pos.row * MATRIX_COLS + pos.col]++;
        total_presses++;
    }
    return pre_process_record_user(keycode, record);
}

// Page zero latches a snapshot and adopts a host-generated nonce once per boot.
// Later pages return six little-endian uint32 counters each (STM32F411).
static void heatmap_reply(uint8_t *data) {
    static uint32_t boot;
    static uint32_t snapshot[HEAT_KEYS];
    uint8_t page = data[3];
    // Status reads leave the daemon's snapshot untouched.
    if (page == 0xff) {
        memset(data + 4, 0, 28);
        if (rgblight_is_enabled()) {
            for (uint8_t i = 0; i < INDICATOR_NUMBER; i++) {
                RGB led = indicator_rgb[INDICATOR_NUMBER - i - 1];
                data[4 + 3 * i] = led.r;
                data[5 + 3 * i] = led.g;
                data[6 + 3 * i] = led.b;
            }
        }
        raw_hid_send(data, 32);
        return;
    }
    if (!page && !boot) {
        memcpy(&boot, data + 4, sizeof(boot));
    }
    memset(data + 4, 0, 28);
    memcpy(data + 4, &boot, sizeof(boot));
    if (!page) {
        memcpy(snapshot, presses, sizeof(snapshot));
        memcpy(data + 8, &total_presses, sizeof(total_presses));
    } else {
        size_t offset = (page - 1) * HEAT_PAGE;
        if (offset >= HEAT_KEYS) {
            return;
        }
        size_t count = HEAT_KEYS - offset;
        memcpy(data + 8, snapshot + offset, MIN(count, HEAT_PAGE) * sizeof(uint32_t));
    }
    raw_hid_send(data, 32);
}

// HOST-DRIVEN LAYER CONTROL ----------------------------------------------------------------------
// Raw HID command outside VIA's id range, sent by qmk-autolayer (github.com/ksc98/qmk-autolayer)
// when a matching window gains or loses focus: [id_host_layer, layer, 1 = on / 0 = off].
// Handled fully here; no reply.
#define id_host_layer 0x42

bool via_command_kb(uint8_t *data, uint8_t length) {
    if (length == 32 && data[0] == 0x43 && data[1] == 'K' && data[2] == 'B') {
        heatmap_reply(data);
        return true;
    }
    if (length < 3 || data[0] != id_host_layer) {
        return false;
    }
    uint8_t layer = data[1];
    if (layer < DYNAMIC_KEYMAP_LAYER_COUNT) {
        if (data[2]) {
            layer_on(layer);
        } else {
            layer_off(layer);
        }
    }
    return true;
}
#endif // VIA_ENABLE
