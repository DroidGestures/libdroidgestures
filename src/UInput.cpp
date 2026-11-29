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
#include <cstring>
#include <cstdlib>
#include <format>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>

extern "C" {
#include <libevdev/libevdev-uinput.h>
}

#include "InputDevice.h"
#include "Log.h"
#include "UInput.h"

UInputDevice::UInputDevice() : uinput(nullptr, &libevdev_uinput_destroy) {
    if ((uinputFd = open("/dev/uinput", O_WRONLY | O_CLOEXEC | O_NONBLOCK)) == -1) {
        Log::err("Failed to open uinput device: {}", strerror(errno));
        exit(errno);
    }
}

UInputDevice::UInputDevice(const std::shared_ptr<InputDevice>& deviceToClone, const std::string& id) : UInputDevice() {
    UInputDevice::cloneFromDevice(deviceToClone, id);
}

UInputDevice::~UInputDevice() {
    uinput.reset();
    close(uinputFd);
}

// cloneFromDevice(): Create a emulated device with all properties of deviceToClone
int UInputDevice::cloneFromDevice(const std::shared_ptr<InputDevice>& deviceToClone, const std::string& id) {
    libevdev_set_name(deviceToClone->evdev, std::format("DroidGestures uinput device ({})", id).c_str());

    libevdev_uinput *ui;
    int ret = libevdev_uinput_create_from_device(deviceToClone->evdev, uinputFd, &ui);
    uinput.reset(ui);

    if (ret != 0) Log::err("Failed to clone from device {}: {}", deviceToClone->devPath, strerror(errno));

    const char* devPath = libevdev_uinput_get_devnode(uinput.get());
    assert(devPath);

    // Wait for udev/init to setup node permission
    while (access(devPath, R_OK) != 0) usleep(200000);
    emulatedDev.openDevice(devPath);

    Log::debug("Device {} created from {}", devPath, deviceToClone->devPath);
    return ret;
}

int UInputDevice::writeEvents(std::vector<input_event>& events) const {
    timespec tv;
    clock_gettime(CLOCK_MONOTONIC, &tv);

    for (auto& e : events) {
        if (e.time.tv_sec == 0) {
            e.time.tv_sec  = tv.tv_sec;
            e.time.tv_usec = tv.tv_nsec / 1000;
        }
    }

    return write(uinputFd, events.data(), events.size() * sizeof(input_event));
}
