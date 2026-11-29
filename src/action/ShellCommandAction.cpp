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

#include <cstdlib>
#include "../Log.h"
#include "ShellCommandAction.h"

void ShellCommandAction::setActivated(bool activate) {
    if (!activate) return;

    Log::info("[ShellCommandAction] Run external command: {}", command);
    system(command.c_str());
}
