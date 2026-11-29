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

#include "../GestureAction.h"

class WindowSwitcherAction : public GestureAction {
    private:
        int totalMove = 0;

    public:
        using GestureAction::GestureAction;

        void setActivated(bool activate)  override;
        void update(double dx, double dy) override;
};
