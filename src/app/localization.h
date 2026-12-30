#pragma once

#include <QStringList>

class QTranslator;

namespace red::core {
enum class InterfaceLanguage;
}

namespace red::app {

/// Applies an explicit formatting locale and loads the UI catalog, if one is needed.
[[nodiscard]] bool initializeLocalization(QTranslator& translator, core::InterfaceLanguage preference,
                                          const QStringList& systemLanguages);

} // namespace red::app
