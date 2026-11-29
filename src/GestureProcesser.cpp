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

#include <cassert>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unistd.h>
#include <linux/input.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>

extern "C" {
#include <libinput.h>
}

#include "GestureAction.h"
#include "GestureProcesser.h"
#include "InputDevice.h"
#include "Log.h"
#include "UInput.h"

void GestureProcesser::updateTouchInfo(uint16_t code, int32_t value) {
    auto& currentSlot = currentTouchInfo.activePoints[currentTouchInfo.currentSlotId];

    switch (code) {
        case ABS_MT_SLOT: {
            assert(value >= 0 && value < currentTouchInfo.activePoints.size());
            currentTouchInfo.currentSlotId = value;
            break;
        }
        case ABS_MT_POSITION_X: {
            currentSlot.currentPos[0] = value;
            break;
        }
        case ABS_MT_POSITION_Y: {
            currentSlot.currentPos[1] = value;
            break;
        }
        case ABS_MT_TRACKING_ID: {
            currentSlot.trackingId = value;
            currentSlot.currentPos.fill(-1);
            currentSlot.initPosSent.fill(false);
            currentSlot.suppressedEvents.clear();
            break;
        }
    }
}

bool GestureProcesser::eventFilter(const input_event& ev) {
    std::lock_guard<std::mutex> lock(currentTouchInfo.mtx);

    // We only care about ABS events
    if (ev.type != EV_ABS) return true;

    // Track touch points by our own, as libinput doesn't expose them
    updateTouchInfo(ev.code, ev.value);

    // Repopulate suppression status after finger down/lift
    if (ev.code == ABS_MT_TRACKING_ID) {
        const auto& fingerCount = currentTouchInfo.activeFingerCount();
        currentTouchInfo.suppressed = (fingerCount >= 3 && customGestures.hasOverrideForFingers(fingerCount));
        return true;
    }

    // Only filter out position events
    if (ev.code == ABS_MT_POSITION_X || ev.code == ABS_MT_POSITION_Y) {
        auto& currentSlot     = currentTouchInfo.activePoints[currentTouchInfo.currentSlotId];
        auto& currentAxisSent = currentSlot.initPosSent[ev.code - ABS_MT_POSITION_X];

        // Always allow setting initial position
        if (currentTouchInfo.suppressed && currentAxisSent) {
            currentSlot.suppressedEvents.push_back(ev);
            return false;
        } else {
            currentAxisSent = true;
        }
    }

    return true;
}

void GestureProcesser::unsuppressPoints() {
    std::lock_guard<std::mutex> lock(currentTouchInfo.mtx);
    std::vector<input_event> buffer;

    if (!currentTouchInfo.suppressed) return;

    Log::debug("Unsuppressing touch point movements");
    buffer.reserve(64);

    // Replay suppressed events
    for (uint8_t i = 0; i < currentTouchInfo.activePoints.size(); i++) {
        auto& touchPoint = currentTouchInfo.activePoints[i];
        if (touchPoint.trackingId == -1 || touchPoint.suppressedEvents.empty()) continue;

        buffer.emplace_back(input_event{
            .time  = touchPoint.suppressedEvents[0].time,
            .type  = EV_ABS,
            .code  = ABS_MT_SLOT,
            .value = i,
        });

        buffer.append_range(touchPoint.suppressedEvents);
        touchPoint.suppressedEvents.clear();
    }

    buffer.emplace_back(input_event{
        .time  = { .tv_sec = 0, .tv_usec = 0 },
        .type  = EV_ABS,
        .code  = ABS_MT_SLOT,
        .value = currentTouchInfo.currentSlotId
    });

    buffer.emplace_back(input_event{
        .time  = { .tv_sec = 0, .tv_usec = 0 },
        .type  = EV_SYN,
        .code  = SYN_REPORT,
        .value = 0
    });

    androidUi->writeEvents(buffer);
    currentTouchInfo.suppressed = false;
}

// monitorGestures(): Start gesture monitoring with libinput
void GestureProcesser::monitorGestures(std::stop_token stoken) {
    const static libinput_interface interface = {
        .open_restricted = [](const char*, int, void* userdata) -> int {
            int fd = reinterpret_cast<InputDevice*>(userdata)->fd;

            // Obtain exclusive lock of the emulated evdev
            ioctl(fd, EVIOCGRAB, (void*) 1);

            return fd;
        },
        .close_restricted = [](int fd, void *) {
            ioctl(fd, EVIOCGRAB, (void*) 0);
        },
    };

    libinput*        li    = libinput_path_create_context(&interface, &libinputUi->emulatedDev);
    libinput_device* liDev = libinput_path_add_device(li, libinputUi->emulatedDev.devPath.c_str());

    if (!(li && liDev)) {
        Log::err("Failed to initialize libinput");
        return;
    }

    epoll_event ev = {
        .events = EPOLLIN,
        .data   = { .fd = libinput_get_fd(li) },
    };

    if ((epollFd = epoll_create1(EPOLL_CLOEXEC)) == -1) {
        Log::err("Failed to initialize epoll fd: {}", strerror(errno));
        exit(EXIT_FAILURE);
    }

    if (epoll_ctl(epollFd, EPOLL_CTL_ADD, ev.data.fd, &ev) == -1) {
        Log::err("Failed to configure epoll fd: {}", strerror(errno));
        exit(EXIT_FAILURE);
    }

    union {
        libinput_event*         generic;
        libinput_event_gesture* gesture;
    } event;

    std::shared_ptr<GestureAction> actionInPerform  = nullptr;
    GestureType                    gestureType      = GestureType::UNKNOWN;
    bool                           gestureTriggered = false;

    while (!stoken.stop_requested()) {
        std::array<epoll_event, 10> ev;
        if (epoll_wait(epollFd, ev.data(), ev.size(), 1000) == -1) {
            if (errno == EINTR) continue;
            break;
        }

        libinput_dispatch(li);

        while ((event.generic = libinput_get_event(li)) != NULL) {
            switch (libinput_event_get_type(event.generic)) {
                case LIBINPUT_EVENT_GESTURE_SWIPE_BEGIN: {
                    Log::debug("Start of {} finger swipe", libinput_event_gesture_get_finger_count(event.gesture));
                    break;
                }
                case LIBINPUT_EVENT_GESTURE_SWIPE_UPDATE: {
                    const auto fingerCount  = libinput_event_gesture_get_finger_count(event.gesture);
                    const auto dx           = libinput_event_gesture_get_dx(event.gesture);
                    const auto dy           = libinput_event_gesture_get_dy(event.gesture);

                    if (gestureType == GestureType::UNKNOWN) {
                        if (std::abs(dx) > std::abs(dy)) {
                            // Swipe left/right
                            gestureType = (dx < 0) ? GestureType::SWIPE_LEFT : GestureType::SWIPE_RIGHT;
                        } else {
                            // Swipe up/down
                            gestureType = (dy < 0) ? GestureType::SWIPE_UP : GestureType::SWIPE_DOWN;
                        }

                        actionInPerform = customGestures.getAction(fingerCount, gestureType);
                    }

                    if (actionInPerform) {
                        actionInPerform->uinputDev = androidUi;

                        if (gestureTriggered) {
                            actionInPerform->update(dx, dy);
                        } else {
                            Log::info("Triggering custom action for {}-finger gesture {}", fingerCount, static_cast<int>(gestureType));
                            actionInPerform->setActivated(true);
                        }
                    } else if (!gestureTriggered) {
                        Log::debug("Custom action not set for {}-finger gesture {}", fingerCount, static_cast<int>(gestureType));

                        // Pass gesture to Android as-is when handler isn't set
                        unsuppressPoints();
                    }

                    gestureTriggered = true;
                    break;
                }
                case LIBINPUT_EVENT_GESTURE_SWIPE_END: {
                    Log::debug("End of {} finger swipe", libinput_event_gesture_get_finger_count(event.gesture));

                    if (actionInPerform) actionInPerform->setActivated(false);

                    actionInPerform  = nullptr;
                    gestureType      = GestureType::UNKNOWN;
                    gestureTriggered = false;

                    break;
                }
                default: break;
            }
            libinput_event_destroy(event.generic);
        }
    }

    libinput_unref(li);
}

GestureProcesser::GestureProcesser(std::shared_ptr<InputDevice> touchpad)
    : forwarder(touchpad),
      touchpad(touchpad),
      libinputUi(std::make_shared<UInputDevice>(touchpad, "monitor")),
      androidUi(std::make_shared<UInputDevice>())
{
    // Grab the original device to prevent Android from reading it
    touchpad->grabDevice(true);

    // Enable all EV_KEY events before creating androidUi for keybind injection
    for (uint16_t i = 1; i <= KEY_MICMUTE; i++) libevdev_enable_event_code(touchpad->evdev, EV_KEY, i, nullptr);
    androidUi->cloneFromDevice(touchpad, "injecter");

    // For libinputUi, forward all incoming events
    // For androidUi, forward all incoming events except motion axis when in suppression mode
    forwarder.addDestination(libinputUi, std::nullopt);
    forwarder.addDestination(androidUi, [this](auto& events){
        for (auto& e : events) {
            if (!eventFilter(e)) {
                e.type = EV_KEY;
                e.code = KEY_RESERVED;
                e.value = 0;
            }
        }
    });
}

GestureProcesser::~GestureProcesser() {
    touchpad->grabDevice(false);
    stop();
}

void GestureProcesser::start() {
    if (monitorThread.has_value()) stop();

    forwarder.start();
    monitorThread.emplace([this](auto stoken) { monitorGestures(stoken); });
}

void GestureProcesser::stop() {
    if (!monitorThread.has_value()) return;

    monitorThread.reset();
    forwarder.stop();

    if (epollFd != -1) {
        close(epollFd);
        epollFd = -1;
    }
}
