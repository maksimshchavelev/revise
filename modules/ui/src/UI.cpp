// Copyright 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>

#include "ui/UI.hpp"                 // for UI header
#include "AndroidKeyboardInsets.hpp" // for AndroidKeyboardInsets
#include "CardEditSession.hpp"       // for CardEditSession
#include "CardSearchModel.hpp"       // for CardSearchModel
#include "CardsModel.hpp"            // for CardsModel wrapper
#include "DeckService.hpp"           // for DeckService wrapper
#include "DecksModel.hpp"            // for DecksModel wrapper
#include "Settings.hpp"              // for Settings
#include "StreakService.hpp"         // for StreakService wrapper
#include "StudyService.hpp"          // for StudyService
#include "ToastService.hpp"          // for ToastService
#include "UpdateChecker.hpp"         // for UpdateChecker
#include <QQmlContext>               // for QQmlContext

namespace ui {

UI::UI() {
    qRegisterMetaType<ToastRequest>("ToastRequest");
    m_engine.addImportPath("qrc:/");
}


void UI::init_engine(const QGuiApplication& app) {
    auto* insets = new AndroidKeyboardInsets{&m_engine};

    if (!m_engine.setExternalSingletonInstance("Revise", "AndroidKeyboardInsets", insets)) {
        qFatal("Failed to register external Revise.AndroidKeyboardInsets singleton");
    }

    insets->install();

    QObject::connect(
        &m_engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    m_engine.loadFromModule("Revise", "App");
}


void UI::enable_debug_bounds(const bool enable) const {
    m_engine.rootContext()->setContextProperty("uiShowBounds", enable);
}


void UI::bind_streak_service(core::IStreakService& streak_service) {
    if (auto* service = new StreakService(streak_service, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "StreakService", service)) {
        qFatal("Failed to register external Revise.StreakService singleton");
    }
}


void UI::bind_deck_service(core::IDeckService& deck_service) {
    if (auto* service = new DeckService(deck_service, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "DeckService", service)) {
        qFatal("Failed to register external Revise.DeckService singleton");
    }
}


void UI::bind_decks_model(core::IDeckService& deck_service, core::IStudyService& study_service) {
    if (auto* model = new DecksModel(deck_service, study_service, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "DecksModel", model)) {
        qFatal("Failed to register external Revise.DecksModel singleton");
    }
}


void UI::bind_cards_model(core::IDeckService& deck_service, core::IStudyService& study_service) {
    auto* model = new CardsModel(deck_service, study_service, &m_engine);

    if (!model) {
        qFatal("Failed to construct CardsModel");
    }

    auto* search_model = new CardSearchModel(deck_service, study_service, *model, &m_engine);

    if (!search_model) {
        qFatal("Failed to construct CardSearchModel");
    }

    if (!m_engine.setExternalSingletonInstance("Revise", "CardsModel", model)) {
        qFatal("Failed to register external Revise.CardsModel singleton");
    }

    if (!m_engine.setExternalSingletonInstance("Revise", "CardSearchModel", search_model)) {
        qFatal("Failed to register external Revise.CardSearchModel singleton");
    }
}


void UI::bind_study_service(core::IStudyService& study_service) {
    if (auto* service = new StudyService(study_service, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "StudyService", service)) {
        qFatal("Failed to register external Revise.StudyService singleton");
    }
}


void UI::bind_toast_service(core::IToastService& toast_service) {
    if (auto* service = new ToastService(toast_service, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "ToastService", service)) {
        qFatal("Failed to register external Revise.ToastService singleton");
    }
}


void UI::bind_card_edit_session(core::ICardEditSession& session) {
    if (auto* service = new CardEditSession(session, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "CardEditSession", service)) {
        qFatal("Failed to register external Revise.CardEditSession singleton");
    }
}


void UI::bind_settings(core::ISettings& settings) {
    if (auto* s = new Settings(settings, &m_engine); !m_engine.setExternalSingletonInstance("Revise", "SettingsService", s)) {
        qFatal("Failed to register external Revise.SettingsService singleton");
    }
}


void UI::bind_loading_screen(LoadingScreen& screen) {
    if (!m_engine.setExternalSingletonInstance("Revise", "LoadingScreenService", &screen)) {
        qFatal("Failed to register external Revise.LoadingScreenService singleton");
    }
}


void UI::bind_router(Router& router) {
    if (!m_engine.setExternalSingletonInstance("Revise", "Router", &router)) {
        qFatal("Failed to register external Revise.Router singleton");
    }
}


void UI::bind_update_checker(core::IUpdateChecker& update_checker) {
    if (auto* s = new UpdateChecker(update_checker, &m_engine);
        !m_engine.setExternalSingletonInstance("Revise", "UpdateChecker", s)) {
        qFatal("Failed to register external Revise.UpdateChecker singleton");
    }
}


QQmlComponent* UI::create_page(const QUrl& source) {
    QQmlComponent* component{nullptr};

    QMetaObject::invokeMethod(
        &m_engine,
        [&]() {
            component = new QQmlComponent(&m_engine, source, &m_engine);

            if (component->isError()) {
                for (const auto& error : component->errors()) {
                    qWarning() << "ui::UI::create_page(): Failed to create component from file" << source << "cause:" << error;
                }
            }
        },
        Qt::BlockingQueuedConnection);

    return component;
}

} // namespace ui
