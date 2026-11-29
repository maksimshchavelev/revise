// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QQmlApplicationEngine> // for QQmlApplicationEngine

#include <core/ICardEditSession.hpp>       // for core::ICardEditSession
#include <core/IUpdateChecker.hpp>         // for core::IUpdateChecker
#include <core/service/IDeckService.hpp>   // for core::IDeckService
#include <core/service/IStreakService.hpp> // for core::IStreakService
#include <core/service/IStudyService.hpp>  // for core::IStudyService
#include <core/service/IToastService.hpp>  // for core::IToastService
#include <core/settings/ISettings.hpp>     // for core::ISettings

#include "LoadingScreen.hpp" // for LoadingScreen
#include "Router.hpp"        // for Router
#include "UIExport.hpp"      // for UI_EXPORT macro

namespace ui {

/**
 * @brief Class that registers QML types and initializes the UI
 */
class UI_EXPORT UI {
  public:
    /**
     * @brief Constructor
     * @note To register QML types, call `UI::init_qml`; to initialize the QML engine, call `UI::init_engine`.
     */
    UI();

    /// @brief Inits the QML engine
    void init_engine(const QGuiApplication& app);

    /// @brief Enables debug bounds
    void enable_debug_bounds(bool enable) const;

    /// @brief Make StreakService accessible from qml
    void bind_streak_service(core::IStreakService& streak_service);

    /// @brief Make DeckService accessible from qml
    void bind_deck_service(core::IDeckService& deck_service);

    /// @brief Make DecksModel accessible from qml
    void bind_decks_model(core::IDeckService& deck_service, core::IStudyService& study_service);

    /// @brief Make CardsModel and CardSearchModel accessible from qml
    void bind_cards_model(core::IDeckService& deck_service, core::IStudyService& study_service);

    /// @brief Make StudyService accessible from qml
    void bind_study_service(core::IStudyService& study_service);

    /// @brief Make ToastService accessible from qml
    void bind_toast_service(core::IToastService& toast_service);

    /// @brief Make CardEditSession accessible from qml
    void bind_card_edit_session(core::ICardEditSession& session);

    /// @brief Make Settings accessible from qml
    void bind_settings(core::ISettings& settings);

    /// @brief Make LoadingScreen accessible from qml
    void bind_loading_screen(LoadingScreen& screen);

    /// @brief Make Router accessible from qml
    void bind_router(Router& router);

    /// @brief Make `core::IUpdateChecker` accessible from qml
    void bind_update_checker(core::IUpdateChecker& update_checker);

    /**
     * @brief Creates a page component
     * @param source `.qml` page file
     * @return Pointer to `QQmlComponent`
     * @note This method is thread-affinity
     */
    QQmlComponent* create_page(const QUrl& source);

  private:
    QQmlApplicationEngine m_engine;
};

} // namespace ui
