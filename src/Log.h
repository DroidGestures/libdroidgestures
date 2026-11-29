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

#include <string>
#include <format>

namespace Log {
    enum LogLevel {
        LOG_ERR  = 3,
        LOG_WARN = 4,
        LOG_INFO = 6,
        LOG_DEBUG = 7,
    };

    void printMessage(const enum LogLevel &level, const std::string &message, const std::format_args &args);

    template<typename... Args>
    inline void debug(const std::string &message, Args&&... args) {
        printMessage(LOG_DEBUG, message, std::make_format_args(args...));
    }

    template<typename... Args>
    inline void info(const std::string &message, Args&&... args) {
        printMessage(LOG_INFO, message, std::make_format_args(args...));
    }

    template<typename... Args>
    inline void warn(const std::string &message, Args&&... args) {
        printMessage(LOG_WARN, message, std::make_format_args(args...));
    }

    template<typename... Args>
    inline void err(const std::string &message, Args&&... args) {
        printMessage(LOG_ERR, message, std::make_format_args(args...));
    }
}
