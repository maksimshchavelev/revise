// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DecksModel.hpp" // for header

#include <QHash>       // for QHash
#include <QMetaObject> // for QMetaObject
#include <algorithm>   // for std::ranges::sort, std::ranges::stable_sort
#include <utility>     // for std::move

namespace {

constexpr int special_deck_id = 0;
constexpr int first_deck_row = 1;

[[nodiscard]] constexpr qint64 total_cards(const core::DeckSummary& summary) noexcept {
    return static_cast<qint64>(summary.new_cards) + summary.review_cards + summary.incorrect_cards;
}

} // namespace


namespace ui {

DecksModel::DecksModel(core::IDeckService& deck_service, core::IStudyService& study_service, QObject* parent) :
    QAbstractListModel(parent), m_deck_service(deck_service), m_study_service(study_service) {

    m_deck_service.connect<core::IDeckService::deck_created>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, deck = event.deck] { on_deck_created(deck); }); });

    m_deck_service.connect<core::IDeckService::deck_imported>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, deck = event.deck] { on_deck_created(deck); }); });

    m_deck_service.connect<core::IDeckService::deck_removed>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, deck = event.deck] { on_deck_removed(deck); }); });

    m_deck_service.connect<core::IDeckService::deck_updated>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, deck = event.deck] { on_deck_updated(deck); }); });

    m_deck_service.connect<core::IDeckService::deck_exported>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, deck = event.deck] { on_deck_updated(deck); }); });

    m_deck_service.connect<core::IDeckService::card_created>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, card = event.card] { on_card_created(card); }); });

    m_deck_service.connect<core::IDeckService::cards_removed>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, cards = event.cards] { on_cards_removed(cards); }); });

    m_deck_service.connect<core::IDeckService::cards_updated>(
        [this](auto& event) { QMetaObject::invokeMethod(this, [this, cards = event.cards] { on_cards_updated(cards); }); });

    m_study_service.connect<core::IStudyService::training_finished>(
        [this](auto&) { QMetaObject::invokeMethod(this, [this] { on_training_finished(); }); });

    reload();
}


int DecksModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(m_decks.size());
}


QVariant DecksModel::data(const QModelIndex& index, const int role) const {
    if (!index.isValid() || index.row() < 0 || static_cast<qsizetype>(index.row()) >= m_decks.size()) {
        return {};
    }

    const auto& [deck, new_cards, review_cards, incorrect_cards] = m_decks.at(index.row());

    switch (role) {
    case NameRole:
        return deck.name;
    case DescriptionRole:
        return deck.description;
    case TimeLimitRole:
        return deck.time_limit;
    case DeckId:
        return deck.id;
    case NewCardsRole:
        return new_cards;
    case ReviewCardsRole:
        return review_cards;
    case IncorrectCardsRole:
        return incorrect_cards;
    case RepeatableToday:
        return new_cards > 0 || review_cards > 0 || incorrect_cards > 0;
    case IsSpecialRole:
        return index.row() == 0;
    default:
        return {};
    }
}


QHash<int, QByteArray> DecksModel::roleNames() const {
    static const QHash<int, QByteArray> roles{{NameRole, "name"},
                                              {DescriptionRole, "description"},
                                              {TimeLimitRole, "timeLimit"},
                                              {NewCardsRole, "newCards"},
                                              {ReviewCardsRole, "reviewCards"},
                                              {IncorrectCardsRole, "incorrectCards"},
                                              {DeckId, "deckId"},
                                              {RepeatableToday, "repeatableToday"},
                                              {IsSpecialRole, "isSpecial"}};

    return roles;
}


void DecksModel::reload() {
    beginResetModel();

    m_decks.clear();
    m_decks.emplace_back(); // special deck. Must be first always

    if (auto res = m_deck_service.deck_summaries().result<>()) {
        std::ranges::sort(
            *res, [](const core::DeckSummary& lhs, const core::DeckSummary& rhs) { return total_cards(lhs) > total_cards(rhs); });

        m_decks.append(std::move(res.value()));
    }

    endResetModel();
}


int DecksModel::find_row(const int deck_id) const noexcept {
    for (qsizetype i = 0; i < m_decks.size(); ++i) {
        if (m_decks.at(i).deck.id == deck_id) {
            return static_cast<int>(i);
        }
    }

    return -1;
}


void DecksModel::on_deck_created(const core::Deck& deck) {
    if (deck.id == special_deck_id) {
        return; // special deck is managed internally
    }

    if (find_row(deck.id) >= 0) {
        return; // already present
    }

    // Fetch the full summary for the new deck from the service.
    // This is the only reliable way to get the aggregated counters.
    if (auto res = m_deck_service.deck_summaries().result<>()) {
        if (const auto it =
                std::ranges::find_if(*res, [&deck](const core::DeckSummary& summary) { return summary.deck.id == deck.id; });
            it != res->end()) {
            insert_deck_summary(*it);
        }
    }
}


void DecksModel::on_deck_removed(const core::Deck& deck) {
    const int row = find_row(deck.id);

    if (row < 0) {
        return;
    }

    beginRemoveRows(QModelIndex(), row, row);
    m_decks.removeAt(row);
    endRemoveRows();
}


void DecksModel::on_deck_updated(const core::Deck& deck) {
    const int row = find_row(deck.id);

    if (row < 0) {
        return;
    }

    // Update deck fields. Counters are not expected to change here,
    // but if the service can provide a fresh summary, use it.
    if (auto res = m_deck_service.deck_summaries().result<>()) {
        if (const auto it =
                std::ranges::find_if(*res, [&deck](const core::DeckSummary& summary) { return summary.deck.id == deck.id; });
            it != res->end()) {
            update_deck_summary(row, *it);
            return;
        }
    }

    // Fallback: update only the deck part, keep counters.
    m_decks[row].deck = deck;

    const QModelIndex idx = index(row, 0);
    emit              dataChanged(idx, idx, {NameRole, DescriptionRole, TimeLimitRole, DeckId});
}


void DecksModel::on_card_created(const core::Card& card) {
    if (card.deck_id == special_deck_id) {
        return;
    }

    refresh_decks({card.deck_id});
}


void DecksModel::on_cards_removed(const QVector<core::Card>& cards) {
    QSet<int> affected_deck_ids;

    for (const auto& card : cards) {
        if (card.deck_id != special_deck_id) {
            affected_deck_ids.insert(card.deck_id);
        }
    }

    if (!affected_deck_ids.isEmpty()) {
        refresh_decks(affected_deck_ids);
    }
}


void DecksModel::on_cards_updated(const QVector<core::Card>& cards) {
    QSet<int> affected_deck_ids;

    for (const auto& card : cards) {
        if (card.deck_id != special_deck_id) {
            affected_deck_ids.insert(card.deck_id);
        }
    }

    if (!affected_deck_ids.isEmpty()) {
        refresh_decks(affected_deck_ids);
    }
}


void DecksModel::on_training_finished() {
    if (auto res = m_deck_service.deck_summaries().result<>()) {
        emit beginResetModel();

        m_decks = std::move(*res);

        std::ranges::sort(m_decks, [](const auto& lhs, const auto& rhs) { return total_cards(lhs) > total_cards(rhs); });

        emit endResetModel();
    }
}


void DecksModel::refresh_decks(const QSet<int>& affected_deck_ids) {
    if (affected_deck_ids.isEmpty()) {
        return;
    }

    if (auto res = m_deck_service.deck_summaries().result<>()) {
        QHash<int, const core::DeckSummary*> new_summaries;
        new_summaries.reserve(res->size());

        for (const auto& summary : *res) {
            new_summaries.insert(summary.deck.id, &summary);
        }

        bool summaries_changed = false;

        for (const int deck_id : affected_deck_ids) {
            if (const int row = find_row(deck_id); row > 0) {
                if (const auto it = new_summaries.constFind(deck_id); it != new_summaries.constEnd()) {
                    if (m_decks.at(row) != *it.value()) {
                        update_deck_summary(row, *it.value());
                        summaries_changed = true;
                    }
                }
            }
        }

        if (summaries_changed) {
            sort_decks();
        }
    }
}


void DecksModel::sort_decks() {
    if (m_decks.size() <= first_deck_row + 1) {
        return;
    }

    auto sorted_decks = m_decks;

    std::ranges::stable_sort(
        sorted_decks.begin() + first_deck_row,
        sorted_decks.end(),
        [](const core::DeckSummary& lhs, const core::DeckSummary& rhs) { return total_cards(lhs) > total_cards(rhs); });

    for (qsizetype target_index = first_deck_row; target_index < sorted_decks.size(); ++target_index) {

        const int target_row = static_cast<int>(target_index);
        const int source_row = find_row(sorted_decks.at(target_index).deck.id);

        if (source_row < first_deck_row || source_row == target_row) {
            continue;
        }

        const int destination_child = source_row > target_row ? target_row : target_row + 1;

        if (!beginMoveRows(QModelIndex(), source_row, source_row, QModelIndex(), destination_child)) {
            continue;
        }

        auto moved_summary = m_decks.takeAt(source_row);
        m_decks.insert(target_row, std::move(moved_summary));

        endMoveRows();
    }
}


void DecksModel::insert_deck_summary(const core::DeckSummary& summary) {
    if (summary.deck.id == special_deck_id || find_row(summary.deck.id) >= 0) {
        return;
    }

    qsizetype    insert_pos = first_deck_row;
    const qint64 total = total_cards(summary);

    for (; insert_pos < m_decks.size(); ++insert_pos) {
        if (total > total_cards(m_decks.at(insert_pos))) {
            break;
        }
    }

    const int insert_row = static_cast<int>(insert_pos);

    beginInsertRows(QModelIndex(), insert_row, insert_row);
    m_decks.insert(insert_row, summary);
    endInsertRows();
}


void DecksModel::update_deck_summary(const int row, const core::DeckSummary& summary) {
    if (row < 0 || static_cast<qsizetype>(row) >= m_decks.size()) {
        return;
    }

    if (m_decks.at(row) == summary) {
        return; // nothing changed
    }

    m_decks[row] = summary;

    const QModelIndex idx = index(row, 0);

    emit dataChanged(
        idx,
        idx,
        {NameRole, DescriptionRole, TimeLimitRole, NewCardsRole, ReviewCardsRole, IncorrectCardsRole, DeckId, RepeatableToday});
}

} // namespace ui
