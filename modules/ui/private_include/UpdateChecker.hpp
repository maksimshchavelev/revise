// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QMutex>                             // for QMutex
#include <QObject>                            // for QObject
#include <QtQmlIntegration/qqmlintegration.h> // for QML_ELEMENT, QML_SINGLETON, QML_UNCREATABLE
#include <core/IUpdateChecker.hpp>            // for core::IUpdateChecker

namespace ui {

/// UI wrapper over `core::IUpdateChecker`
class UpdateChecker : public QObject {
    Q_OBJECT

    QML_ELEMENT
    QML_SINGLETON
    QML_UNCREATABLE("UpdateChecker is provided by C++")

  public:
    /// @brief Create `UpdateChecker` instance
    explicit UpdateChecker(core::IUpdateChecker& update_checker, QObject* parent = nullptr);

    Q_PROPERTY(bool hasUpdate READ has_update NOTIFY checkFinished FINAL)
    Q_PROPERTY(bool hasError READ has_error NOTIFY checkFailed FINAL)
    Q_PROPERTY(QString updateErrorString READ update_error_string NOTIFY checkFailed FINAL)
    Q_PROPERTY(QString updateVersion READ update_version NOTIFY checkFinished FINAL)
    Q_PROPERTY(QDateTime updatePublishedAt READ update_published_at NOTIFY checkFinished FINAL)
    Q_PROPERTY(QString releaseNotes READ release_notes NOTIFY checkFinished FINAL)
    Q_PROPERTY(QString updateUrl READ update_url NOTIFY checkFinished FINAL)

  signals:
    void checkFinished();
    void checkFailed();

  private:
    /// @brief Is update available?
    /// @note See `m_update_info` if method returned `true`
    [[nodiscard]] bool has_update() const noexcept;

    /// @brief Is update failed?
    /// @note See `m_update_error` if method returned `true`
    [[nodiscard]] bool has_error() const noexcept;

    /// @brief Get update version only if update available
    [[nodiscard]] QString update_version() const;

    /// @brief When update was published? Available only if update is available
    [[nodiscard]] QDateTime update_published_at() const;

    /// @brief Get release notes only if update available
    [[nodiscard]] QString release_notes() const;

    /// @brief Get update URL (where update can be downloaded) only if update available
    [[nodiscard]] QString update_url() const;

    /// @brief Get update error string only if update failed
    [[nodiscard]] QString update_error_string() const;

    core::IUpdateChecker&                           m_update_checker; ///< core::IUpdateChecker instance
    mutable QMutex                                  m_mutex;          ///< Mutex for protecting update information or update error
    std::optional<core::IUpdateChecker::UpdateInfo> m_update_info;    ///< Update info
    std::optional<core::IUpdateChecker::Error>      m_update_error;   ///< Update error
};

} // namespace ui
