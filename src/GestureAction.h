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

#pragma once

#include <cstdint>
#include <memory>

#include "UInput.h"

enum class GestureType {
    UNKNOWN,
    SWIPE_UP,
    SWIPE_DOWN,
    SWIPE_LEFT,
    SWIPE_RIGHT,
};

struct GestureAction {
    enum class Type {
        DEFAULT,
        KEYBIND,
        SHELL_CMD,
        WIN_SWITCHER,
    };

    const uint8_t     fingerCount;
    const GestureType gestureType;
    const Type        actionType;

    std::shared_ptr<UInputDevice> uinputDev = nullptr;

    GestureAction(uint8_t fingerCount, GestureType gestureType, Type actionType)
        : fingerCount(fingerCount),
          gestureType(gestureType),
          actionType(actionType) {}

    virtual ~GestureAction() = default;

    virtual void setActivated(bool) {}
    virtual void update(double, double) {}
};
