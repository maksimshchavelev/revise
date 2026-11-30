// Copyright 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>

#include "CardsModel.hpp"

#include <QRegularExpression> // for QRegularExpression
#include <QThreadPool>        // for QThreadPool
#include <algorithm>          // for std::ranges::for_each
#include <utils/String.hpp>   // for String::replace_katex

namespace ui {

CardsModel::CardsModel(core::IDeckService& deck_service, core::IStudyService& study_service, QObject* parent) :
    QAbstractListModel{parent}, m_deck_service{deck_service}, m_study_service{study_service} {
    m_deck_service.connect<core::IDeckService::card_created>([this](const auto& e) {
        QMetaObject::invokeMethod(this, [this, card = e.card]() {
            on_card_created(card);
            emit updated();
        });
    });

    m_deck_service.connect<core::IDeckService::cards_removed>([this](const auto& e) {
        QMetaObject::invokeMethod(this, [this, cards = e.cards]() {
            on_cards_removed(cards);
            emit updated();
        });
    });

    m_deck_service.connect<core::IDeckService::cards_updated>([this](const auto& e) {
        QMetaObject::invokeMethod(this, [this, cards = e.cards]() {
            on_cards_updated(cards);
            emit updated();
        });
    });

    m_study_service.connect<core::IStudyService::training_finished>([this](const auto& e) {
        QMetaObject::invokeMethod(this, [this, deck_id = e.deck_id]() {
            if (deck_id == m_last_deck_id.load(std::memory_order_relaxed)) {
                setDeck(deck_id);
            }
        });
    });
}


int CardsModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_cards.size());
}


QVariant CardsModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_cards.size()) {
        return QVariant{};
    }

    const auto& card = m_cards.at(index.row());

    switch (role) {
    case FrontRole:
        return utils::String::replace_katex(card.front());
    case BackRole:
        return card.back();
    case IdRole:
        return card.id();
    case NextReviewRole:
        return card.next_review();
    case DifficultyRole:
        return card.difficulty();
    case StatusRole:
        return static_cast<int>(card.state());
    case SelectedRole:
        return card.selected();
    default:
        return QVariant{};
    }
}


QHash<int, QByteArray> CardsModel::roleNames() const {
    static QHash<int, QByteArray> roles{{FrontRole, "front"},
                                        {BackRole, "back"},
                                        {IdRole, "id"},
                                        {NextReviewRole, "nextReview"},
                                        {DifficultyRole, "difficulty"},
                                        {StatusRole, "status"},
                                        {SelectedRole, "selected"}};

    return roles;
}


void CardsModel::setDeck(const int deckId) {
    m_last_deck_id.store(deckId);
    const int request_id = m_last_request_id.fetch_add(1) + 1;

    emit deckChanged(deckId);
    emit loadingStarted();

    QThreadPool::globalInstance()->start([this, deckId, request_id]() {
        auto res = m_deck_service.cards(deckId).result<>();

        if (!res) {
            qWarning() << "Failed to fetch cards in cards model:" << res.error().message;
            QMetaObject::invokeMethod(
                this,
                [this, request_id]() {
                    if (request_id == m_last_request_id.load()) {
                        emit loadingFinished();
                    }
                },
                Qt::QueuedConnection);
            return;
        }

        QVector<Card> converted;
        converted.reserve(res->size());
        for (const auto& c : *res) {
            converted.emplace_back(c);
        }

        QMetaObject::invokeMethod(
            this,
            [this, cards = std::move(converted), request_id]() {
                if (request_id != m_last_request_id.load()) {
                    return;
                }

                beginResetModel();
                m_cards = std::move(cards);
                endResetModel();

                emit updated();
                emit loadingFinished();
            },
            Qt::QueuedConnection);
    });
}


void CardsModel::selectCard(const int cardId) noexcept {
    std::ranges::for_each(m_cards, [&, i = std::size_t{0}](auto& card) mutable {
        if (card.id() == cardId && !card.selected()) {
            card.set_selected(true);

            ++m_selected_count;
            const QModelIndex idx = index(static_cast<int>(i));
            emit              dataChanged(idx, idx, {SelectedRole});
            emit              cardSelectionChanged(cardId, true);
        }
        ++i;
    });
}


void CardsModel::deselectCard(int cardId) noexcept {
    std::ranges::for_each(m_cards, [&, i = std::size_t{0}](auto& card) mutable {
        if (card.id() == cardId && card.selected()) {
            card.set_selected(false);

            --m_selected_count;
            const QModelIndex idx = index(static_cast<int>(i));
            emit              dataChanged(idx, idx, {SelectedRole});
            emit              cardSelectionChanged(cardId, false);
        }
        ++i;
    });
}


void CardsModel::selectAll() {
    if (m_cards.isEmpty()) {
        return;
    }

    m_selected_count = static_cast<int>(m_cards.size());

    std::ranges::for_each(m_cards, [this](auto& card) {
        card.set_selected(true);
        emit cardSelectionChanged(card.id(), true);
    });

    emit dataChanged(index(0), index(static_cast<int>(m_cards.size()) - 1), {SelectedRole});
}


void CardsModel::deselectAll() {
    if (m_cards.isEmpty()) {
        return;
    }

    m_selected_count = 0;

    std::ranges::for_each(m_cards, [this](auto& card) {
        card.set_selected(false);
        emit cardSelectionChanged(card.id(), false);
    });

    emit dataChanged(index(0), index(static_cast<int>(m_cards.size()) - 1), {SelectedRole});
}


QVector<int> CardsModel::selectedIds() {
    QVector<int> ids;
    ids.reserve(m_selected_count);

    auto selected = m_cards | std::views::filter(&Card::selected);
    std::ranges::transform(selected, std::back_inserter(ids), &Card::id);

    return ids;
}


QVector<int> CardsModel::ids() {
    QVector<int> ids;
    ids.reserve(m_cards.size());
    std::ranges::transform(m_cards, std::back_inserter(ids), &Card::id);
    return ids;
}


void CardsModel::select_cards(const QVector<int>& ids) {
    const QSet ids_set(ids.begin(), ids.end());

    std::ranges::for_each(m_cards, [&, i = std::size_t{0}](auto& card) mutable {
        if (ids_set.contains(card.id()) && !card.selected()) {
            card.set_selected(true);

            ++m_selected_count;
            const QModelIndex idx = index(static_cast<int>(i));
            emit              dataChanged(idx, idx, {SelectedRole});
            emit              cardSelectionChanged(card.id(), true);
        }
        ++i;
    });
}


int CardsModel::deck_id() const noexcept {
    return m_last_deck_id.load();
}


int CardsModel::cards_count() const noexcept {
    return static_cast<int>(m_cards.size());
}


int CardsModel::new_cards_count() const noexcept {
    const auto count = std::ranges::count_if(m_cards, [](const auto& card) { return card.state() == Card::State::New; });

    return static_cast<int>(count);
}


int CardsModel::review_cards_count() const noexcept {
    const auto count = std::ranges::count_if(m_cards, [](const auto& card) { return card.state() == Card::State::Review; });

    return static_cast<int>(count);
}


int CardsModel::incorrect_cards_count() const noexcept {
    const auto count = std::ranges::count_if(m_cards, [](const auto& card) { return card.state() == Card::State::Incorrect; });

    return static_cast<int>(count);
}


int CardsModel::selected_count() const noexcept {
    return m_selected_count;
}


void CardsModel::on_card_created(const core::Card& card) {
    if (card.deck_id != m_last_deck_id.load()) {
        return;
    }

    const int row = static_cast<int>(m_cards.size());

    beginInsertRows(QModelIndex(), row, row);
    m_cards.emplace_back(card);
    endInsertRows();

    emit updated();
}


void CardsModel::on_cards_removed(const QVector<core::Card>& cards) {
    if (cards.isEmpty() || m_cards.isEmpty()) {
        return;
    }

    QSet<int> ids_to_remove;
    ids_to_remove.reserve(cards.size());
    std::ranges::for_each(cards, [&ids_to_remove](const core::Card& c) { ids_to_remove.insert(c.id); });

    QVector<int> rows_to_remove;
    rows_to_remove.reserve(ids_to_remove.size());
    int selected_removed = 0;

    std::ranges::for_each(m_cards, [&, i = std::size_t{0}](const auto& c) mutable {
        if (ids_to_remove.contains(c.id())) {
            rows_to_remove.push_back(static_cast<int>(i));
            if (c.selected()) {
                ++selected_removed;
            }
        }
        ++i;
    });

    if (rows_to_remove.isEmpty()) {
        return;
    }

    std::ranges::reverse(rows_to_remove);
    std::ranges::for_each(rows_to_remove, [this](const int row) {
        beginRemoveRows(QModelIndex(), row, row);
        m_cards.removeAt(row);
        endRemoveRows();
    });

    m_selected_count -= selected_removed;
    if (m_selected_count < 0) {
        m_selected_count = 0;
    }

    emit updated();
}


void CardsModel::on_cards_updated(const QVector<core::Card>& cards) {
    if (cards.isEmpty() || m_cards.isEmpty()) {
        return;
    }

    const int current_deck = m_last_deck_id.load();

    QHash<int, const core::Card*> updates;
    updates.reserve(cards.size());
    std::ranges::for_each(cards, [&updates](const core::Card& c) { updates.insert(c.id, &c); });

    QVector<int> rows_to_remove;

    std::ranges::for_each(m_cards, [&, i = std::size_t{0}](auto& c) mutable {
        const auto it = updates.constFind(c.id());
        if (it == updates.constEnd()) {
            ++i;
            return;
        }

        const core::Card& updated = *it.value();
        if (updated.deck_id != current_deck) {
            rows_to_remove.push_back(static_cast<int>(i));
        } else {
            const bool was_selected = c.selected();
            c = Card{updated};
            c.set_selected(was_selected);

            const QModelIndex idx = index(static_cast<int>(i));
            emit              dataChanged(idx, idx);
        }
        ++i;
    });

    if (rows_to_remove.isEmpty()) {
        return;
    }

    std::ranges::reverse(rows_to_remove);
    std::ranges::for_each(rows_to_remove, [this](const int row) {
        beginRemoveRows(QModelIndex(), row, row);
        m_cards.removeAt(row);
        endRemoveRows();
    });

    emit updated();
}

} // namespace ui
