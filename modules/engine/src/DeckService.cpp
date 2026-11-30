// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine/DeckService.hpp" // for header
#include <QFileInfo>              // for QFileInfo
#include <QFuture>                // for QFuture
#include <QRegularExpression>     // for QRegularExpression
#include <QStandardPaths>         // for QStandardPaths
#include <QTemporaryDir>          // for QTemporaryDir
#include <QUrl>                   // for QUrl
#include <QtConcurrentRun>        // for QtConcurrent::run
#include <QtGlobal>               // for math
#include <QtMinMax>               // for min / max
#include <utils/Html.hpp>         // for HTML utils
#include <utils/ScopeGuard.hpp>   // for ScopeGuard

#ifdef Q_OS_ANDROID
#include <QCoreApplication> // for QNativeInterface::QAndroidApplication
#include <QJniObject>       // for Android ContentResolver and URI access
#endif

namespace engine {

namespace {

#ifdef Q_OS_ANDROID

/// Retrieves the original document name from Android ContentResolver.
std::expected<QString, QString> get_content_uri_display_name(const QUrl& uri) {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();

    if (!context.isValid()) {
        return std::unexpected(QStringLiteral("Failed to obtain Android application context"));
    }

    const QJniObject content_resolver = context.callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");

    if (!content_resolver.isValid()) {
        return std::unexpected(QStringLiteral("Failed to obtain Android ContentResolver"));
    }

    const QJniObject uri_string = QJniObject::fromString(uri.toString(QUrl::FullyEncoded));

    const QJniObject java_uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;", uri_string.object<jstring>());

    if (!java_uri.isValid()) {
        return std::unexpected(QStringLiteral("Failed to convert content URI to Android Uri"));
    }

    const jobject null_reference = nullptr;

    const QJniObject cursor = content_resolver.callObjectMethod("query",
                                                                "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
                                                                "[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
                                                                java_uri.object<jobject>(),
                                                                null_reference,
                                                                null_reference,
                                                                null_reference,
                                                                null_reference);

    if (!cursor.isValid()) {
        return std::unexpected(QString("ContentResolver returned an invalid cursor for %1").arg(uri.toString()));
    }

    if (!cursor.callMethod<jboolean>("moveToFirst", "()Z")) {
        cursor.callMethod<void>("close", "()V");

        return std::unexpected(QString("ContentResolver returned no metadata for %1").arg(uri.toString()));
    }

    const QJniObject column_name = QJniObject::fromString(QStringLiteral("_display_name"));

    const jint column_index = cursor.callMethod<jint>("getColumnIndex", "(Ljava/lang/String;)I", column_name.object<jstring>());

    if (column_index < 0) {
        cursor.callMethod<void>("close", "()V");

        return std::unexpected(QStringLiteral("ContentResolver does not provide DISPLAY_NAME"));
    }

    const QJniObject java_display_name = cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", column_index);

    cursor.callMethod<void>("close", "()V");

    const QString display_name = java_display_name.toString().trimmed();

    if (display_name.isEmpty()) {
        return std::unexpected(QString("ContentResolver returned an empty document name for %1").arg(uri.toString()));
    }

    return display_name;
}

/// Copies an Android SAF document into a regular local file.
std::expected<void, QString> copy_content_uri_to_local_file(const QUrl& source_uri, const QString& destination_path) {
    QFile source_file(source_uri.toString(QUrl::FullyEncoded));

    if (!source_file.open(QIODevice::ReadOnly)) {
        return std::unexpected(
            QString("Failed to open SAF document '%1': %2").arg(source_uri.toString()).arg(source_file.errorString()));
    }

    QFile destination_file(destination_path);

    if (!destination_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return std::unexpected(
            QString("Failed to create local import file '%1': %2").arg(destination_path).arg(destination_file.errorString()));
    }

    static constexpr qint64 buffer_size = 64 * 4096;

    QByteArray buffer;
    buffer.resize(buffer_size);

    qint64 total_bytes_copied = 0;

    while (true) {
        const qint64 bytes_read = source_file.read(buffer.data(), buffer.size());

        if (bytes_read < 0) {
            return std::unexpected(
                QString("Failed to read SAF document '%1': %2").arg(source_uri.toString()).arg(source_file.errorString()));
        }

        if (bytes_read == 0) {
            break;
        }

        qint64 total_written = 0;

        while (total_written < bytes_read) {
            const qint64 bytes_written = destination_file.write(buffer.constData() + total_written, bytes_read - total_written);

            if (bytes_written <= 0) {
                return std::unexpected(QString("Failed to write local import file '%1': %2")
                                           .arg(destination_path)
                                           .arg(destination_file.errorString()));
            }

            total_written += bytes_written;
        }

        total_bytes_copied += bytes_read;
    }

    if (total_bytes_copied == 0) {
        return std::unexpected(QStringLiteral("Selected SAF document is empty"));
    }

    if (!destination_file.flush()) {
        return std::unexpected(
            QString("Failed to flush local import file '%1': %2").arg(destination_path).arg(destination_file.errorString()));
    }

    destination_file.close();
    source_file.close();

    return {};
}

#endif

} // namespace


DeckService::DeckService(DeckServiceDeps deps) : m_deps{std::move(deps)} {}


QFuture<core::IDeckService::Result<void>> DeckService::create_deck(const DeckDraft& deck) {
    return QtConcurrent::run([this, deck]() -> Result<void> {
        if (auto res = validate_deck_parameters(deck, "create_deck"); !res) {
            dispatch(deck_create_failed{res.error()});
            return res;
        }

        core::Deck new_deck{.name = deck.name,
                            .description = deck.description,
                            .time_limit = deck.time_limit,
                            .new_limit = deck.new_limit,
                            .review_limit = deck.review_limit,
                            .incorrect_limit = deck.incorrect_limit};

        auto create_res = m_deps.deck_storage.create_decks({new_deck});

        if (!create_res) {
            auto error = from_storage_error(create_res.error(), "DeckService::create_deck(): failed to create deck");

            dispatch(deck_create_failed{error});
            return std::unexpected(error);
        }

        if (create_res->empty()) {
            auto error =
                Error::internal_error("DeckService::create_deck(): after creation, deck storage did not return the created deck");

            dispatch(deck_create_failed{error});
            return std::unexpected(error);
        }

        dispatch(deck_created{create_res->first()});
        return {};
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::remove_deck(core::Deck::id_type deck_id) {
    return QtConcurrent::run([this, deck_id]() -> Result<void> {
        auto remove_res = m_deps.deck_storage.remove_decks({deck_id});

        if (!remove_res) {
            auto error = from_storage_error(remove_res.error(), "DeckService::remove_deck(): failed to remove deck");

            dispatch(deck_remove_failed{error});
            return std::unexpected(error);
        }

        if (remove_res->empty()) {
            auto error =
                Error::internal_error("DeckService::remove_deck(): after removing, deck storage did not return the removed deck");

            dispatch(deck_remove_failed{error});
            return std::unexpected(error);
        }

        if (auto res = m_deps.deck_media_storage.remove_deck_media(deck_id); !res) {
            auto error =
                Error::internal_error(QString("DeckService::remove_deck(): failed to remove deck media: %1").arg(res.error()));

            dispatch(deck_remove_failed{error});
            return std::unexpected(error);
        }

        dispatch(deck_removed{remove_res->first()});
        return {};
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::import_deck(const QString& path) {
    return QtConcurrent::run([this, path]() -> Result<void> {
        if (m_import_in_progress.load(std::memory_order_relaxed)) {
            return {};
        }

        utils::ScopeGuard guard([this]() { m_import_in_progress.store(true, std::memory_order_relaxed); },
                                [this]() {
                                    m_import_in_progress.store(false, std::memory_order_relaxed);
                                    dispatch(import_finished{});
                                });

        const auto fail = [this](Error error) -> Result<void> {
            dispatch(import_failed{error});
            return std::unexpected(std::move(error));
        };

        if (path.trimmed().isEmpty()) {
            return fail(Error::internal_error(QStringLiteral("DeckService::import_deck(): selected file URL is empty")));
        }

        core::IDeckImporter::Result<core::ImportResult> import_res{};

        for (const auto& importer : m_deps.importers) {
            import_res = importer->import_from_file(path);

            if (import_res) {
                break;
            }
        }

        if (!import_res) {
            const auto error =
                import_res.error().kind == core::IDeckImporter::Error::NotSupported
                    ? Error::unsupported_format(import_res.error().message)
                    : Error::internal_error(
                          QString("DeckService::import_deck(): importer error: %1").arg(import_res.error().message));
            return fail(error);
        }

        QVector<core::Card> cards_to_update;
        QVector<core::Card> cards_to_insert;

        if (!import_res) {
            auto error =
                Error::internal_error(QString("DeckService::import_deck(): importer error: %1").arg(import_res.error().message));
            return fail(error);
        }

        // Check if a deck with that name exists
        auto deck_fetch_request = m_deps.deck_storage.fetch_decks();

        if (!deck_fetch_request) {
            auto error = Error::internal_error(
                QString("DeckService::import_deck(): could not verify the existence of a deck with the name: %1")
                    .arg(import_res->deck_name));

            return fail(error);
        }

        auto exists_decks_filter = *deck_fetch_request | std::views::filter([&import_res](const auto& deck) {
            return deck.name == import_res->deck_name;
        });

        QVector<core::Deck> exists_decks(exists_decks_filter.begin(), exists_decks_filter.end());

        bool deck_exists = !exists_decks.empty();
        int  deck_id{0};

        core::Deck deck;

        // Get ID if deck exists
        if (deck_exists) {
            deck_id = deck_fetch_request->first().id;
            deck = deck_fetch_request->first();
        } else {
            // else create new deck
            auto res = m_deps.deck_storage.create_decks({core::Deck{.name = import_res->deck_name,
                                                                    .description = import_res->deck_description,
                                                                    .time_limit = 0,
                                                                    .new_limit = 30,
                                                                    .review_limit = 30,
                                                                    .incorrect_limit = 30}});

            if (!res) {
                auto error = from_storage_error(res.error(), "DeckService::import_deck(): failed to create new deck");

                return fail(error);
            }

            deck_id = res->first().id;
            deck = res->first();
        }

        // Update deck parameters
        if (auto res = m_deps.deck_storage.update_decks({core::Deck{.name = import_res->deck_name,
                                                                    .description = import_res->deck_description,
                                                                    .id = deck_id,
                                                                    .time_limit = import_res->time_limit,
                                                                    .new_limit = import_res->new_limit,
                                                                    .review_limit = import_res->review_limit,
                                                                    .incorrect_limit = import_res->incorrect_limit}});
            !res) {
            auto error = from_storage_error(res.error(), "DeckService::import_deck(): failed to update deck");
            return fail(error);
        }

        // Save all images
        auto images = import_res->user_data.value<QMap<QString, QByteArray>>();
        QMap<QString /* image name */, QString /* path to image */> mapped_images;

        for (const auto& [name, data] : images.toStdMap()) {
            if (auto res = m_deps.deck_media_storage.save_image(deck_id, name, data); !res) {
                auto error = Error::internal_error(
                    QString("DeckService::import_deck(): Failed to save deck image with name %1 (deck id: %2), cause: %3")
                        .arg(name)
                        .arg(deck_id)
                        .arg(res.error()));

                return fail(error);
            } else {
                mapped_images[name] = "file://" + res.value();
            }
        }

        // Update img sources
        for (auto& imported_card : import_res->cards) {
            imported_card.back = utils::Html::replace_images_src(imported_card.back, mapped_images);
        }

        // Update cards if deck exists
        if (deck_exists) {
            auto cards = m_deps.deck_storage.fetch_cards(deck_id);

            // error
            if (!cards) {
                auto error = from_storage_error(cards.error(), "DeckService::import_deck(): failed to fetch cards");
                return fail(error);
            }

            // update cards
            for (const auto& card : import_res->cards) {
                auto iter = std::ranges::find_if(cards.value(), [&card](const core::Card& i) { return card.front == i.front; });

                // if card found in database
                if (iter != cards.value().end()) {
                    // update card and save to vector
                    core::Card card_found = std::move(*iter);

                    card_found.back = card.back;
                    card_found.front = card.front;
                    card_found.updated_at = QDateTime::currentDateTime();

                    cards_to_update.push_back(std::move(card_found));
                } else {
                    // insert card to db
                    core::Card new_card = card;
                    new_card.deck_id = deck_id;
                    cards_to_insert.push_back(std::move(new_card));
                }
            }
        } else {
            cards_to_insert = std::move(import_res->cards);

            for (auto& card : cards_to_insert) {
                card.deck_id = deck_id;
            }
        }

        // Update old
        if (auto res = m_deps.deck_storage.update_cards(cards_to_update); !res) {
            auto error = from_storage_error(res.error(), "DeckService::import_deck(): failed to update cards");
            return fail(error);
        }

        // Insert new
        if (auto res = m_deps.deck_storage.create_cards(cards_to_insert); !res) {
            auto error = from_storage_error(res.error(), "DeckService::import_deck(): failed to create cards");
            return fail(error);
        }

        dispatch(deck_imported{deck});
        return {};
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::export_deck(core::Deck::id_type deck_id, const QString& path) {
    return QtConcurrent::run([this, deck_id, path]() -> Result<void> {
        if (m_export_in_progress.load(std::memory_order_relaxed)) {
            return {};
        }

        utils::ScopeGuard guard(
            [this]() { // on enter
                m_export_in_progress.store(true, std::memory_order_relaxed);
            },
            [this]() { // on exit
                m_export_in_progress.store(false, std::memory_order_relaxed);
                dispatch(export_finished{});
            });

        core::Deck          deck;
        QVector<core::Card> cards;
        QString             media_dir;

        if (m_deps.deck_media_storage.has_media_directory(deck_id)) {
            media_dir = m_deps.deck_media_storage.deck_media_folder(deck_id);
        }

        // Fetch deck
        if (auto res = m_deps.deck_storage.fetch_decks(QVector<int>{deck_id})) {
            deck = std::move(res->first());
        } else {
            auto error = from_storage_error(res.error(), "DeckService::export_deck(): failed to fetch decks");

            dispatch(export_failed{error});
            return std::unexpected(error);
        }

        // Fetch card
        if (auto res = m_deps.deck_storage.fetch_cards(deck_id)) {
            cards = std::move(*res);
        } else {
            auto error = from_storage_error(res.error(), "DeckService::export_deck(): failed to fetch cards");

            dispatch(export_failed{error});
            return std::unexpected(error);
        }

        auto export_res = m_deps.deck_exporter.export_to_file(
            core::ExportData{.deck = std::move(deck), .media_directory = std::move(media_dir), .cards = std::move(cards)}, path);

        if (!export_res) {
            auto error =
                Error::internal_error(QString("DeckService::export_deck(): failed to export deck: %1").arg(export_res.error()));

            dispatch(export_failed{error});
            return std::unexpected(error);
        }

        dispatch(deck_exported{deck});
        return {};
    });
}


QFuture<core::IDeckService::Result<core::Deck>> DeckService::deck(core::Deck::id_type deck_id) const {
    return QtConcurrent::run([this, deck_id]() -> Result<core::Deck> {
        auto res = m_deps.deck_storage.fetch_decks(QVector<int>{deck_id});

        if (!res) {
            auto error = from_storage_error(res.error(), "DeckService::deck(): failed to fetch deck");

            dispatch(deck_fetch_failed{error});
            return std::unexpected(error);
        }

        if (res->empty()) {
            auto error = Error::not_found("DeckService::deck(): deck not found");

            dispatch(deck_fetch_failed{error});
            return std::unexpected(error);
        }

        return res->first();
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::update_deck(core::Deck::id_type deck_id, const DeckDraft& deck) {
    return QtConcurrent::run([this, deck_id, deck]() -> Result<void> {
        if (auto res = validate_deck_parameters(deck, "update_deck"); !res) {
            dispatch(deck_update_failed{res.error()});
            return res;
        }

        auto fetch_res = m_deps.deck_storage.fetch_decks({deck_id});

        if (!fetch_res) {
            auto error = from_storage_error(fetch_res.error(), "DeckService::update_deck(): failed to fetch deck");

            dispatch(deck_update_failed{error});
            return std::unexpected(error);
        }

        if (fetch_res->empty()) {
            auto error = Error::not_found("DeckService::update_deck(): deck not found");

            dispatch(deck_update_failed{error});
            return std::unexpected(error);
        }

        core::Deck fetched_deck = fetch_res->first();

        fetched_deck.name = deck.name;
        fetched_deck.description = deck.description;
        fetched_deck.new_limit = deck.new_limit;
        fetched_deck.review_limit = deck.review_limit;
        fetched_deck.incorrect_limit = deck.incorrect_limit;
        fetched_deck.time_limit = deck.time_limit;

        auto update_res = m_deps.deck_storage.update_decks({fetched_deck});

        if (!update_res) {
            auto error = from_storage_error(update_res.error(), "DeckService::update_deck(): failed to update deck");

            dispatch(deck_update_failed{error});
            return std::unexpected(error);
        }

        if (update_res->empty()) {
            auto error =
                Error::internal_error("DeckService::update_deck(): after updating, deck storage did not return the updated deck");

            dispatch(deck_update_failed{error});
            return std::unexpected(error);
        }

        dispatch(deck_updated{update_res->first()});
        return {};
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::create_card(core::Deck::id_type deck_id, const CreateCardDraft& card) {
    return QtConcurrent::run([this, deck_id, card]() -> Result<void> {
        if (utils::Html::plain_text(card.front).isEmpty()) {
            auto error = Error::empty_input("DeckService::create_card(): card front is empty");

            dispatch(card_create_failed{error});
            return std::unexpected(error);
        }

        if (utils::Html::plain_text(card.front).length() > 4096) {
            auto error = Error::validation_failed("DeckService::create_card(): card front is too long");

            dispatch(card_create_failed{error});
            return std::unexpected(error);
        }

        if (utils::Html::plain_text(card.back).isEmpty()) {
            auto error = Error::empty_input("DeckService::create_card(): card back is empty");

            dispatch(card_create_failed{error});
            return std::unexpected(error);
        }

        if (utils::Html::plain_text(card.back).length() > 16384) {
            auto error = Error::validation_failed("DeckService::create_card(): card back is too long");

            dispatch(card_create_failed{error});
            return std::unexpected(error);
        }

        const auto now = QDateTime::currentDateTime();

        core::Card new_card;
        new_card.deck_id = deck_id;
        new_card.difficulty = 2.5f;
        new_card.state = core::Card::State::New;
        new_card.incorrect_streak = 0;
        new_card.interval = 0;
        new_card.next_review = now;
        new_card.created_at = now;
        new_card.updated_at = now;
        new_card.front = card.front;
        new_card.back = card.back;

        auto create_res = m_deps.deck_storage.create_cards({new_card});

        if (!create_res) {
            auto error = from_storage_error(create_res.error(), "DeckService::create_card(): failed to create card");

            dispatch(card_create_failed{error});
            return std::unexpected(error);
        }

        if (create_res->empty()) {
            auto error =
                Error::internal_error("DeckService::create_card(): after creating, storage did not return the created card");

            dispatch(card_create_failed{error});
            return std::unexpected(error);
        }

        dispatch(card_created{create_res->first()});
        return {};
    });
}


QFuture<core::IDeckService::Result<core::Card>> DeckService::card(core::Card::id_type id) const {
    return QtConcurrent::run([this, id]() -> Result<core::Card> {
        // Note: template argument is required by clang (Android build)
        auto fetch_res = m_deps.deck_storage.fetch_cards(QVector<core::Card::id_type>{id});

        if (!fetch_res) {
            auto error = from_storage_error(fetch_res.error(), "DeckService::card(): failed to fetch card");

            dispatch(card_fetch_failed{error});
            return std::unexpected(error);
        }

        if (fetch_res->empty()) {
            auto error = Error::not_found("DeckService::card(): card not found");

            dispatch(card_fetch_failed{error});
            return std::unexpected(error);
        }

        return fetch_res->first();
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::remove_cards(const QVector<core::Card::id_type>& ids) {
    return QtConcurrent::run([this, ids]() -> Result<void> {
        if (ids.empty()) {
            auto error = Error::validation_failed("DeckService::remove_cards(): got empty list of ID's");

            dispatch(card_remove_failed{error});
            return std::unexpected(error);
        }

        auto remove_res = m_deps.deck_storage.remove_cards(ids);

        if (!remove_res) {
            auto error = from_storage_error(remove_res.error(), "DeckService::remove_cards(): failed to remove cards");

            dispatch(card_remove_failed{error});
            return std::unexpected(error);
        }

        if (remove_res->empty()) {
            auto error =
                Error::internal_error("DeckService::remove_cards(): after removing, storage did not return the removed cards");

            dispatch(card_remove_failed{error});
            return std::unexpected(error);
        }

        dispatch(cards_removed{*remove_res});
        return {};
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::update_cards(const QVector<UpdateCardDraft>& cards) {
    return QtConcurrent::run([this, cards]() -> Result<void> {
        for (const auto& card : cards) {
            if (card.front && utils::Html::plain_text(*card.front).isEmpty()) {
                auto error = Error::empty_input("DeckService::update_cards(): card front is empty");

                dispatch(card_update_failed{error});
                return std::unexpected(error);
            }

            if (card.front && utils::Html::plain_text(*card.front).length() > 4096) {
                auto error = Error::validation_failed("DeckService::update_cards(): card front is too long");

                dispatch(card_update_failed{error});
                return std::unexpected(error);
            }

            if (card.back && utils::Html::plain_text(*card.back).isEmpty()) {
                auto error = Error::empty_input("DeckService::update_cards(): card back is empty");

                dispatch(card_update_failed{error});
                return std::unexpected(error);
            }

            if (card.back && utils::Html::plain_text(*card.back).length() > 16384) {
                auto error = Error::validation_failed("DeckService::update_cards(): card back is too long");

                dispatch(card_update_failed{error});
                return std::unexpected(error);
            }

            if (card.difficulty && (*card.difficulty < 0.0f || *card.difficulty > 5.0f)) {
                auto error = Error::validation_failed("DeckService::update_cards(): card difficulty is out of range");

                dispatch(card_update_failed{error});
                return std::unexpected(error);
            }
        }

        QVector<core::Card::id_type> ids;
        ids.reserve(cards.size());
        std::ranges::transform(cards, std::back_inserter(ids), &UpdateCardDraft::id);

        QHash<core::Card::id_type, UpdateCardDraft> drafts;
        drafts.reserve(cards.size());
        std::ranges::for_each(cards, [&drafts](const auto& card) { drafts.insert(card.id, card); });

        auto fetch_res = m_deps.deck_storage.fetch_cards(ids);

        if (!fetch_res) {
            auto error = from_storage_error(fetch_res.error(), "DeckService::update_cards(): failed to fetch cards");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        if (fetch_res->empty()) {
            auto error = Error::not_found("DeckService::update_cards(): cards with this id's not found");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        if (fetch_res->size() < cards.size()) {
            auto error = Error::not_found("DeckService::update_cards(): not all cards were found in the database");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        for (auto& card : *fetch_res) {
            card.front = drafts[card.id].front.value_or(card.front);
            card.back = drafts[card.id].back.value_or(card.back);
            card.difficulty = drafts[card.id].difficulty.value_or(card.difficulty);
            card.state = drafts[card.id].state.value_or(card.state);
            card.next_review = drafts[card.id].next_review.value_or(card.next_review);
            card.updated_at = QDateTime::currentDateTime();
        }

        QVector<core::Card> updates;
        updates.reserve(cards.size());

        auto update_res = m_deps.deck_storage.update_cards({*fetch_res});

        if (!update_res) {
            auto error = from_storage_error(update_res.error(), "DeckService::update_cards(): failed to update card");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        if (update_res->empty()) {
            auto error = Error::internal_error(
                "DeckService::update_cards(): after updating, card storage did not return the updated card");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        dispatch(cards_updated{*fetch_res});
        return {};
    });
}


QFuture<core::IDeckService::Result<void>> DeckService::reset_cards(const QVector<core::Card::id_type>& ids) {
    return QtConcurrent::run([this, ids]() -> Result<void> {
        if (ids.empty()) {
            auto error = Error::empty_input("DeckService::reset_cards(): an empty list of IDs was passed for resetting");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        auto fetched_cards = m_deps.deck_storage.fetch_cards(ids);

        if (!fetched_cards) {
            auto error = from_storage_error(fetched_cards.error(), "DeckService::reset_cards(): failed to fetch cards");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        if (fetched_cards->empty()) {
            auto error = Error::not_found("DeckService::reset_cards(): cards with this id's not found");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        if (fetched_cards->size() < ids.size()) {
            auto error = Error::not_found("DeckService::reset_cards(): not all cards were found in the database");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        for (auto& card : *fetched_cards) {
            card = core::Card{.id = card.id,
                              .next_review = QDateTime::currentDateTime(),
                              .created_at = card.created_at,
                              .updated_at = QDateTime::currentDateTime(),
                              .front = card.front,
                              .back = card.back};
        }

        auto update_res = m_deps.deck_storage.update_cards(*fetched_cards);

        if (!update_res) {
            auto error = from_storage_error(update_res.error(), "DeckService::reset_cards(): failed to update cards");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        if (update_res->empty()) {
            auto error = Error::internal_error(
                "DeckService::reset_cards(): after updating, card storage did not return the updated cards");

            dispatch(card_update_failed{error});
            return std::unexpected(error);
        }

        dispatch(cards_updated{*update_res});
        return {};
    });
}


QFuture<core::IDeckService::Result<QVector<core::DeckSummary>>> DeckService::deck_summaries() const {
    return QtConcurrent::run([this]() -> Result<QVector<core::DeckSummary>> {
        auto decks_res = m_deps.deck_storage.fetch_decks();

        if (!decks_res) {
            auto error = from_storage_error(decks_res.error(), "DeckService::deck_summaries(): failed to fetch decks");
            return std::unexpected(error);
        }

        QVector<core::DeckSummary> summaries;
        summaries.reserve(decks_res->size());

        for (const auto& deck : *decks_res) {
            auto study_info = m_deps.study_engine.get_study_info(deck.id);

            if (!study_info) {
                auto error = Error::internal_error("DeckService::deck_summaries(): failed to get study info");
                return std::unexpected(error);
            }

            core::DeckSummary summary{.deck = deck,
                                      .new_cards = qMin(deck.new_limit, study_info->new_cards),
                                      .review_cards = qMin(deck.review_limit, study_info->consolidate_cards),
                                      .incorrect_cards = qMin(deck.incorrect_limit, study_info->incorrect_cards)};

            summaries.push_back(std::move(summary));
        }

        return summaries;
    });
}


QFuture<core::IDeckService::Result<QVector<core::Card>>> DeckService::cards(core::Deck::id_type deck_id) const {
    return QtConcurrent::run([this, deck_id]() -> Result<QVector<core::Card>> {
        auto fetch_res = m_deps.deck_storage.fetch_cards(deck_id);

        if (!fetch_res) {
            auto error = from_storage_error(fetch_res.error(), "DeckService::cards(): failed to fetch cards");

            dispatch(card_fetch_failed{error});
            return std::unexpected(error);
        }

        return *fetch_res;
    });
}


QFuture<core::IDeckService::Result<QVector<core::Card>>> DeckService::search_cards(const core::CardFilterChain& filters) const {
    return QtConcurrent::run([this, filters]() -> Result<QVector<core::Card>> {
        auto search_res = m_deps.search_engine.search_cards(filters);

        if (!search_res) {
            const auto msg = QString("DeckService::search_cards(): failed to search cards: %1").arg(search_res.error().message);
            return std::unexpected(Error::internal_error(msg));
        }

        return *search_res;
    });
}


core::IDeckService::Error DeckService::from_storage_error(const core::IDeckStorage::Error& error, const QString& message) {
    switch (error.kind) {
    case core::IDeckStorage::ErrorKind::AlreadyExists:
        return Error::already_exists(QString("%1: %2").arg(message, error.message));

    case core::IDeckStorage::ErrorKind::NotFound:
        return Error::not_found(QString("%1: %2").arg(message, error.message));

    default:
        return Error::internal_error(QString("%1: %2").arg(message, error.message));
    }
}


core::IDeckService::Result<void> DeckService::validate_deck_parameters(const DeckDraft& deck, const std::string_view caller) {
    if (deck.name.isEmpty()) {
        auto error = Error::empty_input(QString("DeckService::%1(): deck name is empty").arg(caller));
        return std::unexpected(error);
    }

    if (deck.name.length() > 256) {
        auto error = Error::validation_failed(QString("DeckService::%1(): deck name is too long").arg(caller));
        return std::unexpected(error);
    }

    if (deck.description.length() > 512) {
        auto error = Error::validation_failed(QString("DeckService::%1(): deck description is too long").arg(caller));
        return std::unexpected(error);
    }

    if (deck.new_limit <= 0) {
        auto error = Error::validation_failed(QString("DeckService::%1(): deck new limit is less than 0 or equal 0").arg(caller));
        return std::unexpected(error);
    }

    if (deck.review_limit <= 0) {
        auto error =
            Error::validation_failed(QString("DeckService::%1(): deck review limit is less than 0 or equal 0").arg(caller));
        return std::unexpected(error);
    }

    if (deck.incorrect_limit <= 0) {
        auto error =
            Error::validation_failed(QString("DeckService::%1(): deck incorrect limit is less than 0 or equal 0").arg(caller));
        return std::unexpected(error);
    }

    if (deck.time_limit < 0) {
        auto error = Error::validation_failed(QString("DeckService::%1(): deck time limit is less than 0").arg(caller));
        return std::unexpected(error);
    }

    return {};
}

} // namespace engine
