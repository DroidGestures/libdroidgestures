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
#include "KeybindAction.h"

void KeybindAction::setActivated(bool activate) {
    if (!activate || !uinputDev) return;

    Log::info("[KeybindAction] Start injecting keybind");
    std::vector<input_event> buffer;

    for (int8_t i = 1; i >= 0; i--) {
        for (const auto& key : keys) {
            Log::info("[KeybindAction] Emit key {}, pressed = {}", key, i);

            buffer.emplace_back(input_event{
                .time  = { .tv_sec = 0, .tv_usec = 0 },
                .type  = EV_KEY,
                .code  = key,
                .value = i,
            });
        }

        buffer.emplace_back(input_event{
            .time  = { .tv_sec = 0, .tv_usec = 0 },
            .type  = EV_SYN,
            .code  = SYN_REPORT,
            .value = 0,
        });
    }

    uinputDev->writeEvents(buffer);
}
