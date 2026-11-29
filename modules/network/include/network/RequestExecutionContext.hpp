// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QRestAccessManager> // for QRestAccessManager
#include <QThread>            // for QThread
#include <concepts>           // for concepts

namespace network {

/// @brief The context for executing network requests via `QNetworkAccessManager`
///
/// The class provides a way to call a function in the same thread as the internal `QNetworkAccessManager` and pass a reference to
/// it to that function
class RequestExecutionContext {
  public:
    RequestExecutionContext();
    ~RequestExecutionContext();

    /// @brief Execute a blocking function in the `QRestAccessManager` thread, a reference to which will be passed to this
    /// function
    template <typename Fn>
    std::invoke_result_t<Fn, QRestAccessManager&> exec(Fn&& fn)
        requires std::invocable<Fn, QRestAccessManager&>
    {
        using InvokeResult = std::invoke_result_t<Fn, QRestAccessManager&>;

        if (m_thread.isCurrentThread()) /* we are in the m_rest's thread */ {
            return std::invoke(std::forward<Fn>(fn), m_rest);
        }

        if constexpr (std::is_void_v<InvokeResult>) {
            QMetaObject::invokeMethod(
                &m_rest,
                [this, fn = std::forward<Fn>(fn)] mutable { std::invoke(std::forward<Fn>(fn), m_rest); },
                Qt::BlockingQueuedConnection);
            return;
        } else {
            std::optional<InvokeResult> result;
            QMetaObject::invokeMethod(
                &m_rest,
                [this, fn = std::forward<Fn>(fn), &result] mutable { result.emplace(std::invoke(std::forward<Fn>(fn), m_rest)); },
                Qt::BlockingQueuedConnection);
            return std::move(*result);
        }
    }

  private:
    QThread               m_thread;  ///< Execution thread
    QNetworkAccessManager m_manager; ///< Network access manager
    QRestAccessManager    m_rest;    ///< Rest API access manager
};

} // namespace network
