// Copyright (C) 2025-2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine/StudyEngine.hpp" // for header
#include <QRandomGenerator>       // for QRandomGenerator
#include <algorithm>              // for algorithms
#include <ranges>                 // for std::ranges

namespace engine {

StudyEngine::StudyEngine(StudyEngineDeps deps) : m_deps(deps) {}


std::expected<void, QString> StudyEngine::start(core::Deck::id_type deck_id) {
    m_cards.clear();
    m_trained_cards.clear();

    m_session_state.current_card = std::nullopt;
    m_session_state.flipped = false;
    m_session_state.time_limit = 0;
    m_session_state.time_remaining = 0;

    auto fetched_cards = m_deps.deck_storage.fetch_cards(deck_id);

    if (!fetched_cards) {
        return std::unexpected(QString("Failed to fetch cards to start training, cause: %1").arg(fetched_cards.error().message));
    }

    auto deck_info = m_deps.deck_storage.fetch_decks(QVector<int>{deck_id});

    if (!deck_info) {
        return std::unexpected(QString("Failed to fetch deck info, cause: %1").arg(deck_info.error().message));
    }

    auto filtered_cards = fetched_cards.value() //
                          | std::views::filter([](const auto& card) { return card.next_review <= QDateTime::currentDateTime(); });

    auto new_cards = filtered_cards                                                                              //
                     | std::views::filter([](const auto& card) { return card.state == core::Card::State::New; }) //
                     | std::views::take(deck_info->first().new_limit);                                           //

    auto consolidate_cards = filtered_cards                                                                                 //
                             | std::views::filter([](const auto& card) { return card.state == core::Card::State::Review; }) //
                             | std::views::take(deck_info->first().review_limit);                                           //

    auto incorrect_cards = filtered_cards                                                                                    //
                           | std::views::filter([](const auto& card) { return card.state == core::Card::State::Incorrect; }) //
                           | std::views::take(deck_info->first().incorrect_limit);                                           //

    for (auto& card : new_cards) {
        m_cards.emplaceBack(std::move(card));
    }

    for (auto& card : consolidate_cards) {
        m_cards.emplaceBack(std::move(card));
    }

    for (auto& card : incorrect_cards) {
        m_cards.emplaceBack(std::move(card));
    }

    auto shuffle = [](QQueue<core::Card>& source) {
        QList<core::Card> list;

        while (!source.isEmpty()) {
            list.append(source.dequeue());
        }

        std::ranges::shuffle(list, std::default_random_engine(QRandomGenerator::global()->generate()));

        for (const auto& item : list) {
            source.enqueue(item);
        }
    };

    if (m_cards.empty()) {
        return std::unexpected(QString("Failed to begin studying: nothing to study"));
    }

    shuffle(m_cards);

    m_session_state.current_card = m_cards.head();
    m_session_state.time_limit = deck_info->first().time_limit;
    m_session_state.time_remaining = static_cast<float>(m_session_state.time_limit);

    return {};
}


std::expected<void, QString> StudyEngine::flip() {
    m_session_state.flipped = !m_session_state.flipped;
    return {};
}


std::expected<void, QString> StudyEngine::reload_state() {
    if (!state().current_card) {
        return {};
    }

    auto card = m_deps.deck_storage.fetch_cards(QVector<int>{state().current_card->id});

    if (!card) {
        return std::unexpected(
            QString("Failed to reload study engine state: failed to fetch card: %1").arg(card.error().message));
    }

    if (card->isEmpty()) {
        return std::unexpected(
            QString("Failed to reload study engine state: deck storage returned empty vector").arg(card.error().message));
    }

    state().current_card = std::move(card->first());

    return {};
}


std::expected<void, QString> StudyEngine::abort() {
    m_cards.clear();
    m_trained_cards.clear();
    return {};
}


std::expected<void, QString> StudyEngine::save_trained() {
    if (m_trained_cards.empty()) {
        return {};
    }

    auto       trained_cards = m_trained_cards.values().toVector();
    const auto fetched_cards = m_deps.deck_storage.fetch_cards(trained_cards.first().deck_id);

    if (!fetched_cards) {
        return std::unexpected(QString("Failed to fetch cards, cause: %1").arg(fetched_cards.error().message));
    }

    QHash<core::Card::id_type, core::Card> mapped_cards;
    mapped_cards.reserve(fetched_cards->size());

    std::ranges::for_each(*fetched_cards, [&mapped_cards](const auto& card) mutable { mapped_cards[card.id] = std::move(card); });

    std::ranges::for_each(trained_cards, [&mapped_cards](auto& card) {
        card.front = mapped_cards[card.id].front;
        card.back = mapped_cards[card.id].back;
        card.updated_at = mapped_cards[card.id].updated_at;
    });

    if (auto res = m_deps.deck_storage.update_cards(trained_cards); !res) {
        return std::unexpected(QString("Failed to update cards, cause: %1").arg(res.error().message));
    }

    return {};
}


std::expected<core::IStudyEngine::StudyInfo, QString> StudyEngine::get_study_info(core::Deck::id_type deck_id) const {
    auto fetched_cards = m_deps.deck_storage.fetch_cards(deck_id);

    if (!fetched_cards) {
        return std::unexpected(QString("Failed to fetch cards, cause: %1").arg(fetched_cards.error().message));
    }

    auto filtered_cards = fetched_cards.value() //
                          | std::views::filter([](const auto& card) { return card.next_review <= QDateTime::currentDateTime(); });

    auto deck_info = m_deps.deck_storage.fetch_decks(QVector<int>{deck_id});

    if (!deck_info) {
        return std::unexpected(QString("Failed to fetch deck info, cause: %1").arg(deck_info.error().message));
    }

    // Count
    const auto new_cards = std::ranges::count_if(filtered_cards, [](const auto& card) {
        return card.state == core::Card::State::New; //
    });

    const auto consolidate_cards = std::ranges::count_if(filtered_cards, [](const auto& card) {
        return card.state == core::Card::State::Review; //
    });

    const auto incorrect_cards = std::ranges::count_if(filtered_cards, [](const auto& card) {
        return card.state == core::Card::State::Incorrect; //
    });

    return StudyInfo{
        .new_cards = static_cast<int>(new_cards),                 //
        .consolidate_cards = static_cast<int>(consolidate_cards), //
        .incorrect_cards = static_cast<int>(incorrect_cards),     //
        .time_limit = deck_info->first().time_limit               //
    };
}


StudyEngine::SessionState& StudyEngine::state() {
    return m_session_state;
}


std::expected<StudyEngine::StepResult, QString> StudyEngine::answer(core::Card::difficulty_type difficulty) {
    const core::Card card = m_cards.dequeue();

    if (auto [updated_card, requeue] = m_deps.algorithm.process_answer(card, difficulty); requeue) {
        m_cards.prepend(updated_card);
        m_cards.enqueue(updated_card);
    } else {
        m_trained_cards.insert(card.id, std::move(updated_card));
    }

    m_session_state.flipped = false;

    if (m_cards.isEmpty()) {
        return StepResult{.finished = true, .next_card = std::nullopt};
    }

    return StepResult{.finished = false, .next_card = m_cards.head()};
}


} // namespace engine
