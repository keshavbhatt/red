# app: the QApplication subclass, single-instance guard, CLI parsing.
# Version metadata is generated from CMake, never hand-written.

configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/app/version.h" @ONLY)

qt_add_library(red_app STATIC
    application.cpp
    application.h
    cli_options.cpp
    cli_options.h
    localization.cpp
    localization.h
    logging.cpp
    logging.h
    single_instance.cpp
    single_instance.h
)
red_set_warnings(red_app)

target_include_directories(red_app PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(red_app
    PUBLIC
        red_ui
        Qt6::Network
)

# Keep the extraction scope aligned with LICENSING.md and REUSE.toml.
set_property(TARGET red_core red_services PROPERTY QT_EXCLUDE_SOURCES_FROM_TRANSLATION "licensing/*")
set_property(TARGET red_ui PROPERTY QT_EXCLUDE_SOURCES_FROM_TRANSLATION
    account_dialog.cpp account_dialog.h plans_dialog.cpp plans_dialog.h
    "${PROJECT_SOURCE_DIR}/CHANGELOG.md"
)

set(red_translation_sources "${PROJECT_SOURCE_DIR}/src/main.cpp")
if(NOT LINUX)
    # Keep Linux notification strings in the catalog when updating it on Windows.
    list(APPEND red_translation_sources
        "${PROJECT_SOURCE_DIR}/src/platform/linux/freedesktop_notifier.cpp"
        "${PROJECT_SOURCE_DIR}/src/platform/linux/freedesktop_notifier.h"
    )
endif()

qt_add_translations(red_app
    SOURCE_TARGETS red_app red_core red_platform red_services red_ui red_web ktechpit_apps
    SOURCES ${red_translation_sources}
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/src"
    TS_FILES "${PROJECT_SOURCE_DIR}/translations/red_pt_BR.ts"
    RESOURCE_PREFIX "/i18n"
    LRELEASE_OPTIONS -nounfinished
    MERGE_QT_TRANSLATIONS
    QT_TRANSLATION_CATALOGS qtbase qtwebengine
)
