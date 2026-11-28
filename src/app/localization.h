#pragma once

#include <QStringList>

class QTranslator;

namespace red::core {
enum class InterfaceLanguage;
}

namespace red::app {

/// Loads the Red catalog for a supported UI language. English uses the source strings.
[[nodiscard]] bool loadTranslation(QTranslator& translator, core::InterfaceLanguage preference,
                                   const QStringList& systemLanguages);

} // namespace red::app
