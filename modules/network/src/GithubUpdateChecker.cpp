// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "network/GithubUpdateChecker.hpp" // for header
#include <QJsonObject>                     // for QJsonObject
#include <QJsonParseError>                 // for QJsonParseError
#include <QNetworkReply>                   // for QNetworkReply
#include <QNetworkRequest>                 // for QNetworkRequest
#include <QPromise>                        // for QPromise
#include <QRestReply>                      // for QRestReply
#include <utils/ScopeGuard.hpp>            // for utils::ScopeGuard

namespace network {

GithubUpdateChecker::GithubUpdateChecker(RequestExecutionContext& context, QStringView repository) : m_context{context} {
    constexpr QStringView host = u"https://github.com/";

    if (repository.endsWith(u'/')) {
        repository.chop(1);
    }

    if (const auto pos = repository.lastIndexOf(host); pos == -1) {
        m_url = QString("https://api.github.com/repos/%1/releases/latest").arg(repository);
    } else {
        m_url = QString("https://api.github.com/repos/%1/releases/latest").arg(repository.sliced(pos + host.size()));
    }
}


QFuture<core::IUpdateChecker::Result<std::optional<core::IUpdateChecker::UpdateInfo>>> GithubUpdateChecker::check_for_updates()
    const {
    return m_context.exec([this](QRestAccessManager& manager) mutable {
        auto promise = std::make_shared<QPromise<Result<std::optional<UpdateInfo>>>>();
        promise->start();

        QNetworkRequest request{m_url};
        request.setTransferTimeout(std::chrono::seconds{5});
        request.setRawHeader("User-Agent", "Revise");

        manager.get(request, &manager, [promise](QRestReply& reply) {
            utils::ScopeGuard _{[] {}, [promise] { promise->finish(); }};

            if (reply.isSuccess()) {
                QJsonParseError parse_error;
                const auto      doc = reply.readJson(&parse_error);

                if (!doc || !doc->isObject()) {
                    promise->addResult(std::unexpected(Error::parsing_error("Got invalid JSON")));
                    return;
                }

                const auto obj = doc->object();

                UpdateInfo info{};
                info.release_notes = obj.value(u"body").toString();
                info.published_at = QDateTime::fromString(obj.value(u"published_at").toString(), Qt::ISODate);
                info.url = obj.value(u"html_url").toString();
                info.version = obj.value(u"tag_name").toString().remove('v');

                promise->addResult(info);
                return;
            }

            switch (reply.error()) {
            case QNetworkReply::HostNotFoundError:
            case QNetworkReply::NetworkSessionFailedError:
            case QNetworkReply::TemporaryNetworkFailureError:
            case QNetworkReply::UnknownNetworkError:
                promise->addResult(std::unexpected(Error::network_unavailable(reply.errorString())));
                return;
            case QNetworkReply::TimeoutError:
                promise->addResult(std::unexpected(Error::timeout(QStringLiteral("Timeout"))));
                return;
            case QNetworkReply::ContentNotFoundError:
                promise->addResult(std::unexpected(Error::not_found(QStringLiteral("Page not found"))));
                return;
            default:
                break;
            }

            if (reply.httpStatus() >= 500 && reply.httpStatus() < 600) {
                promise->addResult(std::unexpected(Error::server_error(reply.errorString())));
            } else {
                promise->addResult(std::unexpected(Error::internal_error(reply.errorString())));
            }
        });

        return promise->future();
    });
}


const QUrl& GithubUpdateChecker::api_url() const noexcept {
    return m_url;
}

} // namespace network
