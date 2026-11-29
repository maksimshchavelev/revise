// Copyright (C) 2025-2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Database
#include <io/Database.hpp>                 // for io::Database
#include <io/DatabaseExecutionContext.hpp> // for io::DatabaseExecutionContext

// Streak
#include <core/service/IStreakService.hpp> // for core::IStreakService
#include <io/SqlStreakStorage.hpp>         // for io::SqlStreakStorage

// Algorithms
#include <core/IAlgorithm.hpp> // for core::IAlgorithm

// Importers / Exporters
#include <core/IDeckExporter.hpp> // for core::IDeckExporter
#include <core/IDeckImporter.hpp> // for core::IDeckImporter

// Deck storages
#include <../../../modules/core/include/core/storage/IDeckMediaStorage.hpp>
#include <io/SqlDeckStorage.hpp> // for io::SqlDeckStorage

// Deck service
#include <core/service/IDeckService.hpp> // for core::IDeckService

// Study service and engine
#include <engine/StudyEngine.hpp>  // for engine::StudyEngine
#include <engine/StudyService.hpp> // for engine::StudyService

// Toast service
#include <core/service/IToastService.hpp> // for core::IToastService

// Card edit session
#include <core/ICardEditSession.hpp> // for core::ICardEditSession

// Search engine
#include <core/search/ISearchEngine.hpp> // for core::ISearchEngine

// Settings
#include <core/settings/ISettings.hpp> // for core::ISettings

// Platform
#include <core/service/INotificationService.hpp> // for core::INotificationService
#include <core/service/IPermissionService.hpp>   // for core::IPermissionService

// UI
#include <ui/LoadingScreen.hpp> // for LoadingScreen
#include <ui/Router.hpp>        // for Router
#include <ui/UI.hpp>            // for UI

// Network
#include <network/GithubUpdateChecker.hpp>     // for GithubUpdateChecker
#include <network/RequestExecutionContext.hpp> // for RequestExecutionContext

namespace revise {

class Launcher {
  public:
    Launcher(QGuiApplication& app);

    int run();

  private:
    QGuiApplication& m_app;

    ui::LoadingScreen m_loading_screen;

    std::optional<io::Database>  m_db;         ///< Database
    io::DatabaseExecutionContext m_db_context; ///< Database execution context

    std::shared_ptr<io::SqlStreakStorage> m_streak_storage; ///< Streak storage
    std::unique_ptr<core::IStreakService> m_streak_service; ///< Streak service

    std::unique_ptr<core::IAlgorithm> m_algorithm; /// Study algorithm

    std::unique_ptr<core::IDeckImporter> m_anki_importer;   ///< Anki deck importer
    std::unique_ptr<core::IDeckImporter> m_revise_importer; ///< Revise deck importer
    std::unique_ptr<core::IDeckExporter> m_revise_exporter; ///< Revise deck exporter

    std::unique_ptr<core::IDeckMediaStorage> m_deck_media_storage; ///< Deck media storage
    std::unique_ptr<io::SqlDeckStorage>      m_deck_storage;       ///< Deck storage

    std::unique_ptr<core::IDeckService> m_deck_service; ///< Deck service

    std::unique_ptr<engine::StudyEngine>  m_study_engine;  ///< Study engine
    std::unique_ptr<engine::StudyService> m_study_service; ///< Study service

    std::unique_ptr<core::IToastService> m_toast_service; ///< Toast service

    std::unique_ptr<core::ICardEditSession> m_card_edit_session; ///< Card edit session

    std::unique_ptr<core::ISearchEngine> m_search_engine; ///< Search engine

    std::unique_ptr<core::ISettings> m_settings; ///< Settings

    std::unique_ptr<core::INotificationService> m_notification_service; ///< Notification service
    std::unique_ptr<core::IPermissionService>   m_permission_service;   ///< Permission service

    ui::UI     m_ui;     ///< Main UI class
    ui::Router m_router; ///< Router for page navigation

    std::unique_ptr<core::IUpdateChecker> m_update_checker;  ///< Update checker
    network::RequestExecutionContext      m_request_context; ///< Global RequestExecutionContext instance

    /// @brief Creates services that can be created after the event loop starts
    void init();

    void connect_signals();

    void post_launch();

    void extract_web_bundle();

    void schedule_notifications();

    QString global_data_dir();
};

} // namespace revise