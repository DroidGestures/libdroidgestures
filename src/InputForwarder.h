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

#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>
#include <linux/input.h>

#include "InputDevice.h"
#include "UInput.h"

class InputForwarder {
    private:
        int epollFd = -1;
        const std::shared_ptr<InputDevice> srcDev;

        std::unordered_map<
            std::shared_ptr<UInputDevice>,
            std::optional<std::function<void(std::vector<input_event>&)>>
        > dstDevs;

        std::optional<std::jthread> forwarderThread;

    public:
        InputForwarder(const std::shared_ptr<InputDevice>& src);
        ~InputForwarder();

        void addDestination(const std::shared_ptr<UInputDevice>& dst,
                            const std::optional<std::function<void(std::vector<input_event>&)>>& filter);

        void forwarder(std::stop_token stoken);
        void start();
        void stop();
};
