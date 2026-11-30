
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp
    ${CMAKE_CURRENT_LIST_DIR}/include/*.hpp*
    ${CMAKE_CURRENT_LIST_DIR}/include/*.tpp*)

qt_standard_project_setup(REQUIRES 6.8)

if (WIN32)
    qt_add_executable(apprevise ${SOURCES} "${CMAKE_SOURCE_DIR}/deploy/windows/revise.rc")
else()
    qt_add_executable(apprevise ${SOURCES})
endif()

target_link_libraries(apprevise PRIVATE
    Qt6::Quick
    Qt6::Sql
    Qt6::Concurrent
    Qt6::WebView
    Qt6::Qml
    Qt6::Core
    Qt6::Network
    core
    platform
    ui
    io
    utils
    engine
    network
)

target_include_directories(apprevise PRIVATE
    include
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(apprevise PROPERTIES
#   MACOSX_BUNDLE_GUI_IDENTIFIER com.example.apprevise
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE ${REVISE_WIN32_EXECUTABLE})

if(ANDROID)
    include(FetchContent)

    FetchContent_Declare(
            android_openssl
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
            URL https://github.com/KDAB/android_openssl/archive/refs/heads/master.zip
    )

    FetchContent_MakeAvailable(android_openssl)

    include(${android_openssl_SOURCE_DIR}/android_openssl.cmake)
    add_android_openssl_libraries(apprevise)

    if(NOT TARGET Qt6::QTlsBackendOpenSSLPlugin)
        message(FATAL_ERROR "Qt OpenSSL TLS plugin target is unavailable")
    endif()

    set_target_properties(apprevise PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
            QT_ANDROID_MIN_SDK_VERSION 30
            QT_ANDROID_COMPILE_SDK_VERSION 35
    )
endif()


add_custom_command(TARGET apprevise POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "RELINK apprevise"
)

include(GNUInstallDirs)

# install

if (ANDROID)
  install(TARGETS apprevise
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID)
    install(TARGETS apprevise RUNTIME DESTINATION usr/bin)

    install(FILES ${CMAKE_SOURCE_DIR}/deploy/linux/revise.desktop DESTINATION usr/share/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/deploy/linux/revise.png DESTINATION usr/share/icons/hicolor/256x256/apps)
    install(FILES ${CMAKE_SOURCE_DIR}/deploy/linux/copyright DESTINATION usr/share/doc/libc6)

    install(DIRECTORY ${CMAKE_PREFIX_PATH}/resources/ DESTINATION usr/resources)
    install(DIRECTORY ${CMAKE_PREFIX_PATH}/translations/qtwebengine_locales/ DESTINATION usr/translations/qtwebengine_locales)
    install(PROGRAMS ${CMAKE_PREFIX_PATH}/libexec/QtWebEngineProcess DESTINATION usr/libexec)
endif()

if(WIN32)
    install(TARGETS apprevise RUNTIME DESTINATION .)
endif()
