// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "network/RequestExecutionContext.hpp" // for RequestExecutionContext
#include <QUrl>                                // for QUrl
#include <core/IUpdateChecker.hpp>             // for core::IUpdateChecker

namespace network {

/// @brief Checks for updates in a remote GitHub repository via the GitHub API
class GithubUpdateChecker : public core::IUpdateChecker {
  public:
    /// @brief Create `GithubUpdateChecker` instance with specific remote repository
    /// @param context Reference to `RequestExecutionContext` instance
    /// @param repository Remote repository.
    GithubUpdateChecker(RequestExecutionContext& context, QStringView repository);

    /// @copydoc core::IUpdateChecker::check_for_updates
    [[nodiscard]] QFuture<Result<std::optional<UpdateInfo>>> check_for_updates() const override;

    /// @brief Get the URL used to check for updates.
    /// This URL is parsed from the repository URL passed to the constructor
    [[nodiscard]] const QUrl& api_url() const noexcept;

  private:
    RequestExecutionContext& m_context; ///< Request execution context
    QUrl                     m_url;     ///< Remote repository
};

} // namespace network
