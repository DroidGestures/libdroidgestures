/*
 * Copyright (C) 2026 SupeChicken666 <me@supechicken666.dev>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <cstdint>
#include <vector>

#include "../Log.h"
#include "WindowSwitcherAction.h"

void WindowSwitcherAction::setActivated(bool activate) {
    if (!uinputDev) return;
    totalMove = 0;

    std::vector<input_event> input = {
        {
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_KEY,
            .code  = KEY_LEFTALT,
            .value = static_cast<int>(activate),
        },
        {
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_KEY,
            .code  = KEY_TAB,
            .value = static_cast<int>(activate),
        },
        {
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_SYN,
            .code  = SYN_REPORT,
            .value = 0,
        },
    };

    uinputDev->writeEvents(input);
}

void WindowSwitcherAction::update(double dx, double dy) {
    if (!uinputDev) return;

    std::vector<input_event> buffer;

    switch (gestureType) {
        case GestureType::SWIPE_UP:
        case GestureType::SWIPE_DOWN:
            totalMove += dy;
            break;

        default:
            totalMove += dx;
            break;
    }

    if (totalMove > 70 || totalMove < -70) {
        auto arrowKey = static_cast<uint16_t>((totalMove < 0) ? KEY_LEFT : KEY_RIGHT);

        buffer.emplace_back(input_event{
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_KEY,
            .code  = arrowKey,
            .value = 1,
        });

        buffer.emplace_back(input_event{
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_KEY,
            .code  = arrowKey,
            .value = 0,
        });

        buffer.emplace_back(input_event{
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_SYN,
            .code  = SYN_REPORT,
            .value = 0,
        });

        Log::info("[WindowSwitcherAction] Emit KEY_{}", arrowKey == KEY_LEFT ? "LEFT" : "RIGHT");

        totalMove = 0;
        uinputDev->writeEvents(buffer);
    }
}
