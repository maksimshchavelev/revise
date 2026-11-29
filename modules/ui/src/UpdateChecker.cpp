// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "UpdateChecker.hpp"  // for header
#include <QVersionNumber>     // for QVersionNumber
#include <core/BuildInfo.hpp> // for BuildInfo

namespace ui {

UpdateChecker::UpdateChecker(core::IUpdateChecker& update_checker, QObject* parent) :
    QObject{parent}, m_update_checker{update_checker} {
    m_update_checker.connect<core::IUpdateChecker::check_finished>([this](const auto& e) {
        QMutexLocker _{&m_mutex};

        m_update_error.reset();
        m_update_info = e.info;

        QMetaObject::invokeMethod(this, &UpdateChecker::checkFinished);
    });

    m_update_checker.connect<core::IUpdateChecker::check_failed>([this](const auto& e) {
        QMutexLocker _{&m_mutex};

        m_update_info.reset();
        m_update_error = e.error;

        QMetaObject::invokeMethod(this, &UpdateChecker::checkFailed);
    });
}


bool UpdateChecker::has_update() const noexcept {
    QMutexLocker _{&m_mutex};

    if (!m_update_info) {
        return false;
    }

    const auto           update_version = QVersionNumber::fromString(m_update_info->version);
    const QVersionNumber current_version(core::REVISE_VERSION_MAJOR, core::REVISE_VERSION_MINOR, core::REVISE_VERSION_PATCH);

    if (update_version > current_version) {
        return true;
    }

    // The beta version still needs to be updated to the release version.
    return update_version == current_version && REVISE_BETA_BUILD;
}


bool UpdateChecker::has_error() const noexcept {
    QMutexLocker _{&m_mutex};
    return m_update_error.has_value();
}


QString UpdateChecker::update_version() const {
    QMutexLocker _{&m_mutex};
    return m_update_info.value_or(core::IUpdateChecker::UpdateInfo{}).version;
}


QDateTime UpdateChecker::update_published_at() const {
    QMutexLocker _{&m_mutex};
    return m_update_info.value_or(core::IUpdateChecker::UpdateInfo{}).published_at;
}


QString UpdateChecker::release_notes() const {
    QMutexLocker _{&m_mutex};
    return m_update_info.value_or(core::IUpdateChecker::UpdateInfo{}).release_notes;
}


QString UpdateChecker::update_url() const {
    QMutexLocker _{&m_mutex};
    return m_update_info.value_or(core::IUpdateChecker::UpdateInfo{}).url;
}


QString UpdateChecker::update_error_string() const {
    QMutexLocker _{&m_mutex};

    if (!m_update_error) {
        return {};
    }

    QString cause;

    if (m_update_error->kind == core::IUpdateChecker::ErrorKind::NetworkUnavailable) {
        cause = tr("Сеть недоступна");
    } else if (m_update_error->kind == core::IUpdateChecker::ErrorKind::NotFound) {
        cause = tr("Страница обновления не найдена");
    } else if (m_update_error->kind == core::IUpdateChecker::ErrorKind::ParsingError) {
        cause = tr("Получен некорректный JSON");
    } else if (m_update_error->kind == core::IUpdateChecker::ErrorKind::ServerError) {
        cause = tr("Ошибка сервера");
    } else if (m_update_error->kind == core::IUpdateChecker::ErrorKind::Timeout) {
        cause = tr("Время ожидания ответа сервера истекло");
    } else {
        cause = tr("Неизвестная ошибка");
    }

    if (m_update_error->message.isEmpty()) {
        return cause;
    }

    return QString("%1\n%2").arg(cause, m_update_error->message);
}

} // namespace ui
