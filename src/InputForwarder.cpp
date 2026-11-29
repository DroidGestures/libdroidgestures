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

#include <array>
#include <cstring>
#include <cerrno>
#include <cstdlib>
#include <unistd.h>
#include <sys/epoll.h>

#include "InputForwarder.h"
#include "Log.h"

InputForwarder::InputForwarder(const std::shared_ptr<InputDevice>& src) : srcDev(src) {
    epoll_event ev = {
        .events = EPOLLIN,
        .data   = { .fd = srcDev->fd },
    };

    if ((epollFd = epoll_create1(EPOLL_CLOEXEC)) == -1) {
        Log::err("Failed to initialize epoll fd: {}", strerror(errno));
        exit(EXIT_FAILURE);
    }

    if (epoll_ctl(epollFd, EPOLL_CTL_ADD, srcDev->fd, &ev) == -1) {
        Log::err("Failed to configure epoll fd: {}", strerror(errno));
        exit(EXIT_FAILURE);
    }
}

InputForwarder::~InputForwarder() {
    if (epollFd != -1) close(epollFd);
}

void InputForwarder::addDestination(const std::shared_ptr<UInputDevice>& dst,
                                    const std::optional<std::function<void(std::vector<input_event>&)>>& filter) {
    dstDevs.emplace(dst, filter);
}

void InputForwarder::forwarder(std::stop_token stoken) {
    std::vector<input_event> events;
    events.reserve(64);

    bool sync = false;
    while (!stoken.stop_requested()) {
        auto* currentEvent = &events.emplace_back();

        // Save events into buffer and send them in batches per frame (delimited by SYN_REPORT)
        // so forwarded packets never interleave with injected frames
        int ret = libevdev_next_event(srcDev->evdev, sync ? LIBEVDEV_READ_FLAG_SYNC : LIBEVDEV_READ_FLAG_NORMAL, currentEvent);

        switch (ret) {
            case LIBEVDEV_READ_STATUS_SUCCESS: {
                sync = false;
                break;
            }
            case LIBEVDEV_READ_STATUS_SYNC: {
                // We don't want SYN_DROPPED to reach uinput
                if (currentEvent->type == EV_SYN && currentEvent->code == SYN_DROPPED) {
                    currentEvent = nullptr;
                    events.pop_back();
                }

                sync = true;
                break;
            }
            default: {
                // Remove latest event from buffer since it is invalid
                currentEvent = nullptr;
                events.pop_back();

                if (ret == -EAGAIN) {
                    std::array<epoll_event, 10> ev;
                    if (epoll_wait(epollFd, ev.data(), ev.size(), 1000) == -1) {
                        if (errno == EINTR) continue;
                        return;
                    }
                } else {
                    Log::err("Device disconnected or fatal read error ({})", strerror(-ret));
                    return;
                }

                sync = false;
                break;
            }
        }

        // Send events to uinput if the current event is SYN_REPORT
        if (currentEvent && currentEvent->type == EV_SYN && currentEvent->code == SYN_REPORT) {
            for (const auto& [ui, filter] : dstDevs) {
                if (filter.has_value()) {
                    std::vector<input_event> finalEvents(events);
                    filter.value()(finalEvents);
                    ui->writeEvents(finalEvents);
                } else {
                    ui->writeEvents(events);
                }
            }
            events.clear();
        }
    }
}

void InputForwarder::start() {
    forwarderThread.emplace([this](auto stoken) { forwarder(stoken); });
}

void InputForwarder::stop() {
    forwarderThread.reset();
}
