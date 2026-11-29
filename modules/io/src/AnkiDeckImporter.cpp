// Copyright (C) 2025-2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AnkiDeckImporter.hpp"            // for AnkiDeckImporter
#include <QRegularExpressionMatchIterator> // for QRegularExpressionMatchIterator
#include <QSqlError>                       // for QSqlError
#include <QSqlQuery>                       // for QSqlQuery
#include <QStandardPaths>                  // for QStandardPaths
#include <QTemporaryDir>                   // for QTemporaryDir
#include <QUuid>                           // for QUuid
#include <quazip.h>                        // for QuaZip
#include <quazipfile.h>                    // for QuaZipFile
#include <utils/Android.hpp>               // for Android utils
#include <utils/ScopeGuard.hpp>            // for utils::ScopeGuard
#include <zstd.h>                          // for ZSTD

namespace io {

// Public method
core::IDeckImporter::Result<core::ImportResult> AnkiDeckImporter::import_from_file(const QString& path) const {
    if (path.trimmed().isEmpty()) {
        return std::unexpected(
            Error::failed_to_open_file(QStringLiteral("AnkiDeckImporter::import_from_file(): selected file URL is empty")));
    }

    const QUrl    source_url(path);
    const QString scheme = source_url.scheme().toLower();

    QString local_path;
    QString source_file_name;

    // Keeps the staged document alive until the importer finishes reading it.
    std::unique_ptr<QTemporaryDir> staged_directory;

#ifdef Q_OS_WIN
    const bool is_windows_drive_path =
        path.size() >= 3 && path.at(1) == QLatin1Char(':') && (path.at(2) == QLatin1Char('/') || path.at(2) == QLatin1Char('\\'));
#else
    constexpr bool is_windows_drive_path = false;
#endif

    if (source_url.isLocalFile()) {
        local_path = source_url.toLocalFile();
        source_file_name = QFileInfo(local_path).fileName();

    } else if (scheme == QStringLiteral("content")) {
#ifdef Q_OS_ANDROID
        const auto display_name_result = utils::Android::get_content_uri_display_name(source_url);

        if (!display_name_result) {
            return std::unexpected(Error::failed_to_open_file(
                QString("AnkiDeckImporter::import_from_file(): failed to retrieve SAF document name: %1")
                    .arg(display_name_result.error())));
        }

        source_file_name = QFileInfo(*display_name_result).fileName();
#else
        return std::unexpected(Error::not_supported(QStringLiteral("Content URI is not supported on this platform")));
#endif

    } else if (scheme.isEmpty() || is_windows_drive_path) {
        local_path = path;
        source_file_name = QFileInfo(local_path).fileName();

    } else {
        return std::unexpected(Error::not_supported(QString("Unsupported URL scheme '%1': %2").arg(scheme, path)));
    }

    if (source_file_name.isEmpty()) {
        return std::unexpected(
            Error::failed_to_open_file(QStringLiteral("AnkiDeckImporter::import_from_file(): filename is empty")));
    }

    static const QRegularExpression extension_regex(R"(\.([A-Za-z0-9]+)(?:\s*\(\d+\))?$)");

    const auto extension_match = extension_regex.match(source_file_name);

    if (!extension_match.hasMatch() || extension_match.captured(1).compare(QStringLiteral("apkg"), Qt::CaseInsensitive) != 0) {
        return std::unexpected(Error::not_supported(
            QString("AnkiDeckImporter::import_from_file(): unsupported file format: %1").arg(source_file_name)));
    }

    if (scheme == QStringLiteral("content")) {
#ifdef Q_OS_ANDROID
        const QString temp_location = QStandardPaths::writableLocation(QStandardPaths::TempLocation);

        if (temp_location.isEmpty()) {
            return std::unexpected(Error::failed_to_open_file(QStringLiteral("Temporary directory is unavailable")));
        }

        staged_directory =
            std::make_unique<QTemporaryDir>(QDir(temp_location).filePath(QStringLiteral("revise_import_source_XXXXXX")));

        if (!staged_directory->isValid()) {
            return std::unexpected(Error::failed_to_open_file(
                QString("Failed to create staging directory: %1").arg(staged_directory->errorString())));
        }

        local_path = staged_directory->filePath(QStringLiteral("source_archive"));

        if (auto res = utils::Android::copy_content_uri_to_local_file(source_url, local_path); !res) {
            return std::unexpected(Error::failed_to_open_file(QString("Failed to stage SAF document: %1").arg(res.error())));
        }
#endif
    }

    if (local_path.isEmpty()) {
        return std::unexpected(Error::failed_to_open_file(QStringLiteral("Resolved local file path is empty")));
    }

    const QFileInfo source_file_info(local_path);

    if (!source_file_info.exists() || !source_file_info.isFile()) {
        return std::unexpected(Error::failed_to_open_file(QString("Source file does not exist: %1").arg(local_path)));
    }

    core::ImportResult result{};

    const QString base_temp_dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString import_dir = base_temp_dir + "/anki_import_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString db_path = import_dir + "/collection";
    const QString unpacked_media_path = import_dir + "/unpacked_media";
    QMap<QString /* image name */, QByteArray /* binary image */> mapped_images;

    if (!QDir().mkdir(import_dir)) {
        return std::unexpected(Error::internal(QString("Failed to create temporary import directory: %1").arg(import_dir)));
    }

    QSqlDatabase anki_db = QSqlDatabase::addDatabase("QSQLITE", "anki_import");
    anki_db.setDatabaseName(db_path);

    utils::ScopeGuard _([]() {},
                        [&]() {
                            QDir(import_dir).removeRecursively();
                            anki_db.close();
                            QSqlDatabase::removeDatabase("anki_import");
                        });

    // Unzip .apkg
    if (const auto res = unzip(local_path, import_dir); !res.has_value()) {
        return std::unexpected(Error::extraction_failed(QString("Failed to unzip .apkg file: %1").arg(res.error())));
    }

    // Unzip collection.anki21b
    if (auto res = decompress_zstd_file(import_dir + "/collection.anki21b", db_path); !res.has_value()) {
        return std::unexpected(
            Error::extraction_failed(QString("Failed to decompress collection.anki21b file: %1").arg(res.error())));
    }

    if (!QFile::exists(db_path)) {
        return std::unexpected(Error::file_corrupted(QString("Internal database by path '%1' not found").arg(db_path)));
    }

    // Unzip media
    if (auto res = decompress_zstd_file(import_dir + "/media", unpacked_media_path); !res.has_value()) {
        return std::unexpected(Error::extraction_failed(QString("Failed to decompress media: %1").arg(res.error())));
    }

    if (!QFile::exists(unpacked_media_path)) {
        return std::unexpected(
            Error::file_corrupted(QString("Unzipped media directory not found by path: %1").arg(unpacked_media_path)));
    }

    // Map media
    for (const auto& [image_name, archive_name] : map_images(unpacked_media_path).toStdMap()) {
        const QString archive_path = QString("%1/%2").arg(import_dir).arg(archive_name);
        const QString unpacked_path = QString("%1/unpacked_%2").arg(import_dir).arg(archive_name);
        if (auto res = decompress_zstd_file(archive_path, unpacked_path); !res.has_value()) {
            return std::unexpected(
                Error::extraction_failed(QString("Failed to image file '%1', cause: %2").arg(image_name, res.error())));
        }

        if (QFile file(unpacked_path); file.open(QIODevice::ReadOnly)) {
            QByteArray data = file.readAll();
            file.close();
            mapped_images[image_name] = std::move(data);
        } else {
            return std::unexpected(
                Error::failed_to_open_file(QString("Failed to open unzipped image file: %1").arg(unpacked_path)));
        }
    }

    // Save to res
    result.user_data = QVariant::fromValue(std::move(mapped_images));

    if (!anki_db.open()) {
        return std::unexpected(
            Error::file_corrupted(QString("Failed to open anki DB in provided .apkg: %1").arg(anki_db.lastError().text())));
    }

    // Select cards
    QSqlQuery cards_query(anki_db);
    QSqlQuery deck_name_query(anki_db);

    cards_query.prepare("SELECT notes.flds FROM cards JOIN notes ON notes.id = cards.nid");
    deck_name_query.prepare("SELECT name FROM decks");

    if (!cards_query.exec()) {
        return std::unexpected(
            Error::internal(QString("Failed to fetch cards from provided .apkg: %1").arg(anki_db.lastError().text())));
    }

    if (!deck_name_query.exec()) {
        return std::unexpected(
            Error::internal(QString("Failed to fetch deck name from provided .apkg: %1").arg(anki_db.lastError().text())));
    }

    deck_name_query.next(); // skip `Default`
    if (!deck_name_query.next()) {
        return std::unexpected(Error::internal("Table with decks in provided .apkg is empty"));
    }

    result.deck_name = deck_name_query.value("name").toString();
    result.deck_description = QString(); // TODO: implement reading description from Anki DB
    result.new_limit = 30;               // TODO: implement fetching from Anki DB
    result.review_limit = 30;            // TODO: implement fetching from Anki DB
    result.incorrect_limit = 30;         // TODO: implement fetching from import settings
    result.time_limit = 0;               // TODO: implement fetching from import settings

    constexpr QChar FIELD_SEP{31}; // anki separator

    while (cards_query.next()) {
        const QString     flds = cards_query.value("flds").toString();
        const QStringList fields = flds.split(FIELD_SEP);

        if (fields.size() < 2) {
            continue; // broken note
        }

        QString front = fields.at(0).trimmed();
        QString back = fields.at(1).trimmed();

        result.cards.push_back(core::Card{.id = 0,      // not taken into account
                                          .deck_id = 0, // not taken into account
                                          .difficulty = 2.5f,
                                          .state = core::Card::State::New, // new
                                          .incorrect_streak = 0,
                                          .interval = 0,
                                          .time_limit = 0, // not taken into account
                                          .next_review = QDateTime::currentDateTime(),
                                          .created_at = QDateTime::currentDateTime(),
                                          .updated_at = QDateTime::currentDateTime(),
                                          .front = std::move(front),
                                          .back = std::move(back)});
    }

    return result;
}

// Public method
QString AnkiDeckImporter::format_name() const {
    return "anki";
}

// Private method
std::expected<void, QString> AnkiDeckImporter::unzip(const QString& zip_path, const QString& target_dir) {
    QuaZip zip(zip_path);
    if (!zip.open(QuaZip::mdUnzip)) {
        return std::unexpected("Cannot open zip file " + zip_path);
    }

    QuaZipFile file(&zip);
    const QDir dir(target_dir);

    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        file.open(QIODevice::ReadOnly);

        QString out_path = dir.filePath(zip.getCurrentFileName());

        QFile out(out_path);

        if (!QDir().mkpath(QFileInfo(out).absolutePath())) {
            return std::unexpected(QString("Failed to create out file '%1' when decompressing").arg(out_path));
        }

        if (!out.open(QIODevice::WriteOnly)) {
            return std::unexpected(QString("Failed to open out file '%1' when decompressing").arg(out_path));
        }

        out.write(file.readAll());

        file.close();
        out.close();
    }

    zip.close();
    return {};
}

// Private method
std::expected<void, QString> AnkiDeckImporter::decompress_zstd_file(const QString& src_path, const QString& dest_path) {
    QFile in(src_path);
    if (!in.open(QIODevice::ReadOnly))
        return std::unexpected(QString("Failed to open source: %1").arg(src_path));

    QFile out(dest_path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return std::unexpected(QString("Failed to open destination: %1").arg(dest_path));

    ZSTD_DCtx* dctx = ZSTD_createDCtx();
    if (!dctx)
        return std::unexpected("ZSTD_createDCtx failed");

    const size_t inBufSize = ZSTD_DStreamInSize();   // recommended input buffer size
    const size_t outBufSize = ZSTD_DStreamOutSize(); // recommended output buffer size

    std::vector<char> inBuf(inBufSize);
    std::vector<char> outBuf(outBufSize);

    ZSTD_inBuffer  input{inBuf.data(), 0, 0};
    ZSTD_outBuffer output{outBuf.data(), outBufSize, 0};

    std::optional<QString> error;

    while (!in.atEnd()) {
        qint64 bytesRead = in.read(inBuf.data(), static_cast<qint64>(inBufSize));
        if (bytesRead <= 0) {
            error = "Read error";
            break;
        }
        input.src = inBuf.data();
        input.size = static_cast<size_t>(bytesRead);
        input.pos = 0;

        while (input.pos < input.size) {
            output.pos = 0;
            size_t ret = ZSTD_decompressStream(dctx, &output, &input);
            if (ZSTD_isError(ret)) {
                error = QString("ZSTD_decompressStream failed: %1").arg(ZSTD_getErrorName(ret));
                break;
            }
            if (output.pos > 0) {
                qint64 wrote = out.write(outBuf.data(), static_cast<qint64>(output.pos));
                if (wrote != static_cast<qint64>(output.pos)) {
                    error = "Write error";
                    break;
                }
            }
        }
        if (error)
            break;
    }

    // flush final frames
    while (!error) {
        output.pos = 0;
        ZSTD_inBuffer emptyIn{nullptr, 0, 0};
        size_t        ret = ZSTD_decompressStream(dctx, &output, &emptyIn);
        if (ZSTD_isError(ret)) {
            error = QString("ZSTD final flush failed: %1").arg(ZSTD_getErrorName(ret));
            break;
        }
        if (output.pos == 0)
            break;
        qint64 wrote = out.write(outBuf.data(), static_cast<qint64>(output.pos));
        if (wrote != static_cast<qint64>(output.pos)) {
            error = "Write error";
            break;
        }
    }

    ZSTD_freeDCtx(dctx);
    out.close();
    in.close();

    if (error) {
        QFile::remove(dest_path);
        return std::unexpected(*error);
    }

    return {};
}

// Private method
QMap<QString, QString> AnkiDeckImporter::map_images(const QString& media_path) {
    QMap<QString, QString> result;

    QFile file(media_path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "map_images: failed to open media file:" << media_path;
        return result;
    }

    // Read entire file (media files are typically not huge)
    const QByteArray raw = file.readAll();
    file.close();

    // Convert to QString using Latin1 to reliably preserve ASCII ranges inside arbitrary binary data.
    // Filenames like "paste-...jpg" are ASCII, so this is safe and avoids UTF-8 decoding quirks.
    const QString text = QString::fromLatin1(raw);

    // Regular expression to find image filenames like:
    //   paste-<hex-or-alphanum>.jpg
    //   paste-<...>.png
    // Adjust regex if you have other naming schemes.
    static const QRegularExpression re(R"(paste-[A-Za-z0-9_\-]+(?:\.[A-Za-z0-9]+))", QRegularExpression::CaseInsensitiveOption);

    QRegularExpressionMatchIterator it = re.globalMatch(text);

    int index = 0;
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (!m.hasMatch())
            continue;

        const QString image_name = m.captured(0).trimmed();
        if (image_name.isEmpty())
            continue;

        // If duplicate image_name appears, we *do not* remap the key; keep first mapping.
        // This behaviour is intentional: QMap keys must be unique and typical Anki exports
        // have unique paste-... filenames. If duplicates are possible and undesirable,
        // consider using QMultiMap or mapping to QVector<QString>.
        if (!result.contains(image_name)) {
            result.insert(image_name, QString::number(index));
            ++index;
        } else {
            // Duplicate encountered: still increment index to keep archive counting consistent
            // (so the next unique name maps to the correct numeric archive).
            ++index;
        }
    }

    // If nothing matched, result will be empty.
    return result;
}

} // namespace io
