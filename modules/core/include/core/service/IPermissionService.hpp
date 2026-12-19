// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace core {

/// @brief Permission type
enum class Permission {
    POST_NOTIFICATIONS,
    INTERNET,
    SCHEDULE_EXACT_ALARM,
    READ_EXTERNAL_STORAGE,
    WRITE_EXTERNAL_STORAGE
};

/**
 * @brief Permission request interface
 *
 * This class is needed to request permission on a specific platform. Behavior depends on implementation. You must
 * implement the `IPermissionService::request` and `IPermissionService::check` methods yourself, depending on the
 * platform.
 *
 * @note An object of this class must live long enough.
 */
class IPermissionService {
  public:
    virtual ~IPermissionService() = default;

    /**
     * @brief Checks whether permission has been granted
     * @param permission Permission name
     * @return `true` if permission is granted
     * @note Implement this method yourself
     */
    virtual bool check(Permission permission) const noexcept = 0;

    /**
     * @brief Request permission
     * @param permission Permit name
     * @note Implement this method yourself
     */
    virtual void request(Permission permission) const noexcept = 0;
};

} // namespace core
