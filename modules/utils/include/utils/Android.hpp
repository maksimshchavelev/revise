// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QUrl>     // for QUrl
#include <expected> // for std::expected

namespace utils {

/// @brief Utils for Android
class Android final {
  public:
    /**
     * @brief Retrieves the display name of a document selected through SAF.
     * @param source_url Content URI of the document.
     * @return Document display name or an error message.
     */
    static std::expected<QString, QString> get_content_uri_display_name(const QUrl& source_url);

    /**
     * @brief Copies a document selected through SAF into a local file.
     * @param source_url Content URI of the document.
     * @param destination_path Destination file path.
     * @return Success or an error message.
     */
    static std::expected<void, QString> copy_content_uri_to_local_file(const QUrl& source_url, const QString& destination_path);
};

} // namespace utils
