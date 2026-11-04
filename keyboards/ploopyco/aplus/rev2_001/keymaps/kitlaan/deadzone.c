// SPDX-License-Identifier: GPL-2.0-or-later

/* The acceleration curve scales slow motion down, but it never stops it:
   the rounding carry lets noise counts through one at a time, and the
   cursor creeps while the hand rests on the ball. This gate holds motion
   back below a speed threshold instead, so a still hand means a still
   cursor. The speed is in thousandths of a ball count per millisecond, at
   1000 DPI, which are the units the acceleration module measures its
   velocity in, so the two settings stay comparable. */

#include QMK_KEYBOARD_H

#include "printf.h"

#include "kitlaan.h"
#include "deadzone.h"

/* An exponentially-decayed sum of recent ball counts. At a steady rate of
   r counts per ms it settles at r times the window, so the speed is the
   energy divided by the window. The decay rides the gaps between the
   counts of a slow roll, and closes the gate a moment after motion stops. */
static float    deadzone_energy = 0;
static uint32_t deadzone_last   = 0;

/* The stored value is in thousandths of a count per ms. Zero means the
   compile-time default, which also covers EEPROM written before this
   field existed. */
static float deadzone_threshold(void) {
    return user_config.pointer_deadzone ? user_config.pointer_deadzone / 1000.0f : POINTING_DEADZONE_THRESHOLD_MILLI / 1000.0f;
}

void deadzone_task(report_mouse_t* report) {
    float dt = timer_elapsed32(deadzone_last);
    deadzone_last = timer_read32();

    /* Decay toward zero. A long gap with no calls clears it at once. */
    if (dt >= POINTING_DEADZONE_WINDOW_MS) {
        deadzone_energy = 0;
    } else {
        deadzone_energy *= 1.0f - dt / POINTING_DEADZONE_WINDOW_MS;
    }

    /* The current report counts toward opening the gate, so a slow push
       travels a little before the cursor follows. */
    deadzone_energy += abs(report->x) + abs(report->y);

    /* dpi_array[] is the board's own record of the current DPI, so this
       costs no sensor traffic. Normalizing by it keeps the threshold
       meaningful when the DPI key cycles. */
    const float velocity = deadzone_energy / POINTING_DEADZONE_WINDOW_MS * 1000.0f / dpi_array[keyboard_config.dpi_config];

    if (velocity < deadzone_threshold()) {
        report->x = 0;
        report->y = 0;
    }
}

/* Shift plus the acceleration toggle raises the deadzone, Ctrl lowers it.
   One long blink for a raise, two short for a lower, three when the value
   already sits at the end of its range. */
void deadzone_adjust(int8_t direction) {
    int16_t stored = user_config.pointer_deadzone ? user_config.pointer_deadzone : POINTING_DEADZONE_THRESHOLD_MILLI;

    stored += direction * POINTING_DEADZONE_STEP_MILLI;

    if (stored < 1 || stored > 255) {
        rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 3);
        dprintf("Pointer deadzone at its limit.\n");
        return;
    }

    user_config.pointer_deadzone = stored;
    eeconfig_update_user(user_config.raw);

    if (direction > 0) {
        rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT * 2);
    } else {
        rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 2);
    }
    dprintf("Pointer deadzone: %d/1000 counts per ms.\n", stored);
}
