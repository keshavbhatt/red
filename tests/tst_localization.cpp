#include "app/localization.h"
#include "core/downloads/download_job.h"
#include "core/settings/settings.h"
#include "core/theme/theme_service.h"
#include "services/engine_manager.h"
#include "ui/settings_dialog.h"
#include "web/request_interceptor.h"

#include <QComboBox>
#include <QLocale>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QTranslator>

using namespace Qt::StringLiterals;
using red::core::InterfaceLanguage;

class TestLocalization : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initializesLocalization_data()
    {
        QTest::addColumn<InterfaceLanguage>("preference");
        QTest::addColumn<QStringList>("systemLanguages");
        QTest::addColumn<bool>("expectsCatalog");
        QTest::addColumn<QLocale>("expectedLocale");

        const QLocale regionalFormat(QLocale::French, QLocale::Canada);
        const QLocale portuguese(QLocale::Portuguese, QLocale::Brazil);
        QTest::newRow("system Portuguese")
            << InterfaceLanguage::System << portuguese.uiLanguages() << true << regionalFormat;
        QTest::newRow("system English first")
            << InterfaceLanguage::System << QStringList{u"en-US"_s, u"pt-BR"_s} << false << regionalFormat;
        QTest::newRow("system Portuguese second")
            << InterfaceLanguage::System << QStringList{u"fr-FR"_s, u"pt-BR"_s} << true << regionalFormat;
        QTest::newRow("unsupported region")
            << InterfaceLanguage::System << QLocale(QLocale::Portuguese, QLocale::Portugal).uiLanguages()
            << false << regionalFormat;
        QTest::newRow("unsupported language")
            << InterfaceLanguage::System << QStringList{u"fr-CA"_s} << false << regionalFormat;
        QTest::newRow("explicit Portuguese")
            << InterfaceLanguage::PortugueseBrazil << QStringList{u"en"_s} << true << portuguese;
        QTest::newRow("explicit English")
            << InterfaceLanguage::English << QStringList{u"pt-BR"_s} << false
            << QLocale(QLocale::English, QLocale::UnitedStates);
    }

    void initializesLocalization()
    {
        QFETCH(InterfaceLanguage, preference);
        QFETCH(QStringList, systemLanguages);
        QFETCH(bool, expectsCatalog);
        QFETCH(QLocale, expectedLocale);

        const auto restoreLocale = qScopeGuard([previous = QLocale()] { QLocale::setDefault(previous); });
        QLocale::setDefault(QLocale(QLocale::French, QLocale::Canada));
        QTranslator translator;
        QCOMPARE(red::app::initializeLocalization(translator, preference, systemLanguages), expectsCatalog);
        QCOMPARE(QLocale(), expectedLocale);
        if (expectsCatalog) {
            QCOMPARE(translator.filePath(), u":/i18n/red_pt_BR.qm"_s);
            QVERIFY(QCoreApplication::installTranslator(&translator));
        }
        QCOMPARE(QCoreApplication::translate("TestLocalization", "Source text"), u"Source text"_s);

        red::core::DownloadJob job;
        job.state = red::core::DownloadState::Downloading;
        job.downloadedBytes = 50;
        job.totalBytes = 100;
        job.bytesPerSecond = 10;
        job.etaSeconds = 5;
        job.itemIndex = 2;
        job.itemCount = 3;
        QCOMPARE(job.statusLine(), expectsCatalog ? u"50 B de 100 B · 10 B/s · tempo restante: 0:05 · 2 de 3"_s
                                                  : u"50 B of 100 B · 10 B/s · 0:05 left · 2 of 3"_s);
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
