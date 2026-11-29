// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "network/GithubUpdateChecker.hpp" // for header
#include <QJsonObject>                     // for QJsonObject
#include <QJsonParseError>                 // for QJsonParseError
#include <QNetworkReply>                   // for QNetworkReply
#include <QNetworkRequest>                 // for QNetworkRequest
#include <QPromise>                        // for QPromise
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
    return m_context.exec([this](QNetworkAccessManager& manager) {
        auto promise = std::make_shared<QPromise<Result<std::optional<UpdateInfo>>>>();
        promise->start();

        QNetworkRequest request{m_url};
        request.setTransferTimeout(std::chrono::seconds{5});
        request.setRawHeader("User-Agent", "Revise");

        const auto reply = manager.get(request);

        QObject::connect(reply, &QNetworkReply::finished, [reply, promise] {
            utils::ScopeGuard _{[] {},
                                [promise, reply] {
                                    promise->finish();
                                    reply->deleteLater();
                                }};

            if (reply->error() == QNetworkReply::NoError) {
                const QByteArray raw_body = reply->readAll();

                if (raw_body.isEmpty()) {
                    promise->addResult(std::unexpected(Error::parsing_error("Got empty body")));
                    return;
                }

                QJsonParseError     parse_error;
                const QJsonDocument doc = QJsonDocument::fromJson(raw_body, &parse_error);

                if (parse_error.error != QJsonParseError::NoError || !doc.isObject()) {
                    promise->addResult(std::unexpected(Error::parsing_error("Got invalid JSON")));
                    return;
                }

                const auto obj = doc.object();

                UpdateInfo info{};

                info.release_notes = obj.value(u"body").toString();
                info.published_at = QDateTime::fromString(obj.value(u"published_at").toString());
                info.url = obj.value(u"html_url").toString();
                info.version = obj.value("tag_name").toString().remove('v');

                promise->addResult(info);
            } else if (reply->error() == QNetworkReply::HostNotFoundError ||
                       reply->error() == QNetworkReply::NetworkSessionFailedError ||
                       reply->error() == QNetworkReply::TemporaryNetworkFailureError ||
                       reply->error() == QNetworkReply::UnknownNetworkError) {
                promise->addResult(std::unexpected(Error::network_unavailable(reply->errorString())));
            } else if (reply->error() == QNetworkReply::TimeoutError) {
                promise->addResult(std::unexpected(Error::timeout("Timeout")));
            } else if (reply->error() == QNetworkReply::ContentNotFoundError) {
                promise->addResult(std::unexpected(Error::not_found("Page not found")));
            } else if (reply->error() == QNetworkReply::UnknownServerError) {
                promise->addResult(std::unexpected(Error::server_error(reply->errorString())));
            } else {
                promise->addResult(std::unexpected(Error::internal_error(reply->errorString())));
            }
        });

        return promise->future();
    });
}


const QUrl& GithubUpdateChecker::api_url() const noexcept {
    return m_url;
}

} // namespace network
