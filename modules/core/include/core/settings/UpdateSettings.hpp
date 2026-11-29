// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString> // for QString

namespace core {

/// @brief Update Check Service Settings
class UpdateSettings {
  public:
    UpdateSettings() = default;
    virtual ~UpdateSettings() = default;

    /// @brief Should check for updates on startup?
    [[nodiscard]] virtual bool check_for_updates() const = 0;

    /// @brief Enable or disable automatic checks for updates at startup
    virtual void set_check_for_updates(bool enabled) = 0;
};

} // namespace core
