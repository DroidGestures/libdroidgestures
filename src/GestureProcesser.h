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

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "GestureAction.h"
#include "InputDevice.h"
#include "InputForwarder.h"
#include "UInput.h"

class GestureProcesser {
    private:
        struct TouchInfo {
            struct TouchPoint {
                int32_t                trackingId  = -1;
                std::array<int32_t, 2> currentPos  = {-1, -1};
                std::array<bool, 2>    initPosSent = {false, false};

                std::vector<input_event> suppressedEvents;
            };

            std::mutex                 mtx           = {};
            std::array<TouchPoint, 10> activePoints  = {};
            uint8_t                    currentSlotId = 0;
            bool                       suppressed    = false;

            inline uint8_t activeFingerCount() const {
                uint8_t result = 0;
                for (const auto& p : activePoints) { if (p.trackingId != -1) result++; }
                return result;
            }
        } currentTouchInfo;

        InputForwarder forwarder;
        std::optional<std::jthread> monitorThread;
        int epollFd = -1;

        void updateTouchInfo(uint16_t code, int32_t value);
        bool eventFilter(const input_event& ev);

        void unsuppressPoints();
        void monitorGestures(std::stop_token stoken);

    public:
        const std::shared_ptr<InputDevice> touchpad;
        const std::shared_ptr<UInputDevice> libinputUi, androidUi;


        struct GestureInfo {
            std::vector<std::shared_ptr<GestureAction>> activeActions;

            inline bool hasOverrideForFingers(uint8_t fingers) const {
                for (const auto& a : activeActions) { if (a->fingerCount == fingers) return true; }
                return false;
            }

            inline const std::shared_ptr<GestureAction> getAction(uint8_t fingers, GestureType type) const {
                for (const auto& a : activeActions) { if (a->fingerCount == fingers && a->gestureType == type) return a; }
                return nullptr;
            }
        } customGestures;

        GestureProcesser(std::shared_ptr<InputDevice> touchpad);
        ~GestureProcesser();

        void start();
        void stop();
};
