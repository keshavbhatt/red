#include "app/localization.h"
#include "core/settings/settings.h"
#include "core/theme/theme_service.h"
#include "services/engine_manager.h"
#include "ui/settings_dialog.h"
#include "web/request_interceptor.h"

#include <QComboBox>
#include <QLocale>
#include <QTemporaryDir>
#include <QTest>
#include <QTranslator>

using namespace Qt::StringLiterals;
using red::core::InterfaceLanguage;

class TestLocalization : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void loadsCatalog_data()
    {
        QTest::addColumn<InterfaceLanguage>("preference");
        QTest::addColumn<QStringList>("systemLanguages");
        QTest::addColumn<bool>("expectsCatalog");

        QTest::newRow("system Portuguese")
            << InterfaceLanguage::System << QLocale(QLocale::Portuguese, QLocale::Brazil).uiLanguages() << true;
        QTest::newRow("system English first")
            << InterfaceLanguage::System << QStringList{u"en-US"_s, u"pt-BR"_s} << false;
        QTest::newRow("system Portuguese second")
            << InterfaceLanguage::System << QStringList{u"fr-FR"_s, u"pt-BR"_s} << true;
        QTest::newRow("unsupported region")
            << InterfaceLanguage::System << QLocale(QLocale::Portuguese, QLocale::Portugal).uiLanguages() << false;
        QTest::newRow("unsupported language") << InterfaceLanguage::System << QStringList{u"fr-CA"_s} << false;
        QTest::newRow("explicit Portuguese") << InterfaceLanguage::PortugueseBrazil << QStringList{u"en"_s} << true;
        QTest::newRow("explicit English") << InterfaceLanguage::English << QStringList{u"pt-BR"_s} << false;
    }

    void loadsCatalog()
    {
        QFETCH(InterfaceLanguage, preference);
        QFETCH(QStringList, systemLanguages);
        QFETCH(bool, expectsCatalog);

        QTranslator translator;
        QCOMPARE(red::app::loadTranslation(translator, preference, systemLanguages), expectsCatalog);
        if (expectsCatalog) {
            QCOMPARE(translator.filePath(), u":/i18n/red_pt_BR.qm"_s);
            QCoreApplication::installTranslator(&translator);
        }
        QCOMPARE(QCoreApplication::translate("TestLocalization", "Source text"), u"Source text"_s);
    }

    void languageChoicePersistsAndResets()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"red.ini"_s);
        red::core::Settings settings(path);
        red::core::ThemeService theme(settings);
        red::services::EngineManager engine(settings);
        red::web::RequestInterceptor interceptor;
        red::ui::SettingsDialog dialog(settings, theme, engine, interceptor, false);
        const QString portuguese = u"Português (Brasil)"_s;
        QComboBox* choice = nullptr;
        for (QComboBox* candidate : dialog.findChildren<QComboBox*>()) {
            if (candidate->findText(portuguese) != -1) {
                choice = candidate;
                break;
            }
        }
        QVERIFY(choice);
        QCOMPARE(choice->currentText(), u"System default"_s);
        choice->setCurrentText(portuguese);
        settings.sync();
        QCOMPARE(red::core::Settings(path).interfaceLanguage(), InterfaceLanguage::PortugueseBrazil);
        choice->setCurrentText(u"English"_s);
        settings.sync();
        QCOMPARE(red::core::Settings(path).interfaceLanguage(), InterfaceLanguage::English);
        settings.resetToDefaults();
        QCOMPARE(red::core::Settings(path).interfaceLanguage(), InterfaceLanguage::System);
    }
};

QTEST_MAIN(TestLocalization)
#include "tst_localization.moc"
