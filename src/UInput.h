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

#include <memory>
#include <string>
#include <vector>
#include <linux/input.h>

extern "C" {
#include <libevdev/libevdev-uinput.h>
}

#include "InputDevice.h"

class UInputDevice {
    private:
        std::unique_ptr<libevdev_uinput, decltype(&libevdev_uinput_destroy)> uinput;

    public:
        int         uinputFd;
        InputDevice emulatedDev;

        UInputDevice();
        UInputDevice(const std::shared_ptr<InputDevice>& deviceToClone, const std::string& id);
        ~UInputDevice();

        int cloneFromDevice(const std::shared_ptr<InputDevice>& deviceToClone, const std::string& id);
        int writeEvents(std::vector<input_event>& events) const;
};
