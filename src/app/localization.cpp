#include "app/localization.h"

#include "core/settings/settings.h"

#include <QLocale>
#include <QTranslator>

using namespace Qt::StringLiterals;

namespace red::app {

bool loadTranslation(QTranslator& translator, core::InterfaceLanguage preference,
                     const QStringList& systemLanguages)
{
    const QLocale brazilianPortuguese(QLocale::Portuguese, QLocale::Brazil);
    if (preference == core::InterfaceLanguage::System) {
        for (const QString& language : systemLanguages) {
            const QLocale locale(language);
            if (locale.language() == QLocale::English) {
                return false;
            }
            // Match the region explicitly. Qt also supplies fallback tags such as pt-Latn and pt.
            if (language == u"pt-BR" || language == u"pt-Latn-BR") {
                preference = core::InterfaceLanguage::PortugueseBrazil;
                break;
            }
        }
    }
    return preference == core::InterfaceLanguage::PortugueseBrazil &&
           translator.load(brazilianPortuguese, u"red"_s, u"_"_s, u":/i18n"_s);
}

} // namespace red::app
