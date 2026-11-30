// Copyright (C) 2025-2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QQueue>                        // for QQueue
#include <core/IAlgorithm.hpp>           // for core::IAlgorithm
#include <core/IStudyEngine.hpp>         // for core::IStudyEngine
#include <core/storage/IDeckStorage.hpp> // for core::IDeckStorage

namespace engine {

/**
 * @brief The structure describes dependencies for `engine::StudyEngine`.
 */
struct StudyEngineDeps {
    core::IAlgorithm&   algorithm;    ///< Study algorithm
    core::IDeckStorage& deck_storage; ///< Deck storage
};

/**
 * @brief Learning engine implementation
 */
class StudyEngine final : public core::IStudyEngine {
  public:
    explicit StudyEngine(StudyEngineDeps deps);

    /// @copydoc core::IStudyEngine::start
    std::expected<void, QString> start(core::Deck::id_type deck_id) override;

    /// @copydoc core::IStudyEngine::answer
    [[nodiscard]] std::expected<StepResult, QString> answer(core::Card::difficulty_type difficulty) override;

    /// @copydoc core::IStudyEngine::flip
    std::expected<void, QString> flip() override;

    /// @copydoc core::IStudyEngine::state
    [[nodiscard]] SessionState& state() override;

    /// @copydoc core::IStudyEngine::reload_state
    std::expected<void, QString> reload_state() override;

    /// @copydoc core::IStudyEngine::abort
    std::expected<void, QString> abort() override;

    /// @copydoc core::IStudyEngine::save_trained
    std::expected<void, QString> save_trained() override;

    /// @copydoc core::IStudyEngine::get_study_info
    [[nodiscard]] std::expected<StudyInfo, QString> get_study_info(core::Deck::id_type deck_id) const override;

  private:
    QQueue<core::Card>                     m_cards{};         ///< Cards to study
    QHash<core::Card::id_type, core::Card> m_trained_cards{}; ///< Cards Studied
    SessionState                           m_session_state{}; ///< Training Session State
    StudyEngineDeps                        m_deps;            ///< Deps
};

} // namespace engine
