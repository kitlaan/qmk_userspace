// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

/* A speed deadzone for the ball. See deadzone.c for why the acceleration
   curve alone cannot hold the cursor still. */
void deadzone_task(report_mouse_t* report);

/* Raise or lower the deadzone by one step. Blink and persist the result. */
void deadzone_adjust(int8_t direction);
