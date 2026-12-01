// The injected bundle: every resource exists, parses as JavaScript, and the
// profile-level installation works for both modes (ADR-006).

#include "web/script_bundle.h"

#include <QApplication>
#include <QJSEngine>
#include <QTest>
#include <QWebEngineProfile>
#include <QWebEngineScriptCollection>

using namespace Qt::StringLiterals;
using red::core::AppMode;
using red::web::ScriptBundle;

class TestWebScripts : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void everyResourceExistsAndParses()
    {
        QStringList all = ScriptBundle::bootstrapResources(AppMode::Desktop);
        for (const QString& r : ScriptBundle::bootstrapResources(AppMode::Tv)) {
            if (!all.contains(r)) {
                all << r;
            }
        }
        QVERIFY(all.size() >= 12);
        QJSEngine engine;
        for (const QString& resource : all) {
            const QString source = ScriptBundle::readResource(resource);
            QVERIFY2(!source.isEmpty(), qPrintable(resource));
            const QJSValue result =
                engine.evaluate(u"(function(){ 'use strict'; "_s + source + u"\n})"_s, resource);
            QVERIFY2(!result.isError(), qPrintable(resource + u": "_s + result.toString()));
        }
    }

    // hooks.js + adblock.js in a bare engine: real ad data is stripped from a
    // player response, YouTube's ad-blocker decoy (the ad keys set to true)
    // comes back whole (issues #29, #31, #34).
    void adblockStripsAdsButNotTheDecoy()
    {
        QJSEngine engine;
        const QString harness = uR"JS(
            var window = this;
            var logged = [];
            window.__red = {
                config: { adblock: true },
                onConfig: function () {}, onBridge: function () {},
                report: function (name, e) { logged.push('report ' + name + ': ' + e); },
                log: function (m) { logged.push(String(m)); },
                style: function () {}, unstyle: function () {},
                isTv: function () { return false; }, isMusic: function () { return false; }
            };
            var document = { addEventListener: function () {}, querySelector: function () { return null; },
                             getElementById: function () { return null; } };
            window.addEventListener = function () {};
            function MutationObserver() {}
            MutationObserver.prototype.observe = function () {};
            MutationObserver.prototype.disconnect = function () {};
        )JS"_s;
        QJSValue result = engine.evaluate(harness, u"harness"_s);
        QVERIFY2(!result.isError(), qPrintable(result.toString()));
        for (const QString& resource : {u":/scripts/hooks.js"_s, u":/scripts/adblock.js"_s}) {
            result = engine.evaluate(ScriptBundle::readResource(resource), resource);
            QVERIFY2(!result.isError(), qPrintable(resource + u": "_s + result.toString()));
        }
        auto roundTrip = [&engine](const QString& json) {
            QJSValue parse = engine.evaluate(u"(function (t) { return JSON.stringify(JSON.parse(t)); })"_s);
            return parse.call({QJSValue(json)}).toString();
        };

        const QString decoy =
            uR"({"adPlacements":true,"playerAds":true,"playerResponse":{"adPlacements":true,"playerAds":true,"playerConfig":{}},"playerConfig":{}})"_s;
        QCOMPARE(roundTrip(decoy), decoy);

        const QString real =
            uR"({"playabilityStatus":{"status":"OK"},"streamingData":{"formats":[]},"adPlacements":[{"x":1}],"adSlots":[{}],"playerAds":[{}],"adBreakHeartbeatParams":"Q0FB","videoDetails":{"videoId":"abc"}})"_s;
        QCOMPARE(roundTrip(real),
                 uR"({"playabilityStatus":{"status":"OK"},"streamingData":{"formats":[]},"videoDetails":{"videoId":"abc"}})"_s);

        // Nested, as /youtubei/v1/next and the watch page carry it.
        QCOMPARE(roundTrip(uR"({"playerResponse":{"videoDetails":{},"adPlacements":[{}],"adBreakParams":"x"}})"_s),
                 uR"({"playerResponse":{"videoDetails":{}}})"_s);
        // A string on something that is not a player response is left alone.
        QCOMPARE(roundTrip(uR"({"adPlacements":[],"adBreakHeartbeatParams":"x"})"_s),
                 uR"({"adBreakHeartbeatParams":"x"})"_s);
    }

    void headerBlocksArePresent()
    {
        for (const QString& resource : ScriptBundle::bootstrapResources(AppMode::Tv)) {
            if (resource.contains(u"qwebchannel"_s)) {
                continue;
            }
            const QString source = ScriptBundle::readResource(resource);
            QVERIFY2(source.startsWith(u"// name:"_s), qPrintable(resource));
            QVERIFY2(source.contains(u"// on-fail:"_s), qPrintable(resource));
        }
    }

    void modeSelectsTvScripts()
    {
        const QStringList desktop = ScriptBundle::bootstrapResources(AppMode::Desktop);
        const QStringList tv = ScriptBundle::bootstrapResources(AppMode::Tv);
        QVERIFY(desktop.contains(u":/scripts/theme-control.js"_s));
        QVERIFY(!desktop.contains(u":/scripts/tv/gamepad.js"_s));
        QVERIFY(tv.contains(u":/scripts/tv/gamepad.js"_s));
        QVERIFY(!tv.contains(u":/scripts/mini-player.js"_s));
        QVERIFY(tv.contains(u":/scripts/adblock.js"_s));
        QCOMPARE(desktop.first(), u":/qtwebchannel/qwebchannel.js"_s);
        QCOMPARE(desktop.at(1), u":/scripts/bootstrap.js"_s);
        QCOMPARE(desktop.at(2), u":/scripts/hooks.js"_s);
    }

    void modeSelectsMusicScripts()
    {
        const QStringList music = ScriptBundle::bootstrapResources(AppMode::Music);
        QVERIFY(music.contains(u":/scripts/media-session.js"_s));
        QVERIFY(music.contains(u":/scripts/adblock.js"_s));
        QVERIFY(music.contains(u":/scripts/sponsorblock.js"_s));
        QVERIFY(music.contains(u":/scripts/background-play.js"_s));
        QVERIFY(!music.contains(u":/scripts/hide-shorts.js"_s));
        QVERIFY(!music.contains(u":/scripts/theme-control.js"_s));
        QVERIFY(!music.contains(u":/scripts/mini-player.js"_s)); // the desktop page's own
        QVERIFY(music.contains(u":/scripts/music/mini-player.js"_s));
        QVERIFY(!ScriptBundle::bootstrapResources(AppMode::Desktop)
                     .contains(u":/scripts/music/mini-player.js"_s));
        QVERIFY(!music.contains(u":/scripts/dislikes.js"_s));
        QVERIFY(!music.contains(u":/scripts/tv/gamepad.js"_s));
        QVERIFY(ScriptBundle::bootstrapResources(AppMode::Tv).contains(u":/scripts/hide-shorts.js"_s));
        QVERIFY(ScriptBundle::bootstrapResources(AppMode::Desktop).contains(u":/scripts/hide-shorts.js"_s));
    }

    void installsOnProfile()
    {
        QWebEngineProfile profile; // off-the-record
        ScriptBundle bundle(profile);
        bundle.installBootstrap({{u"mode"_s, u"desktop"_s}}, AppMode::Desktop);
        QVERIFY(bundle.isInstalled(u"bootstrap"_s));
        QCOMPARE(profile.scripts()->count(), 1);
        const QString source = profile.scripts()->find(u"red:bootstrap"_s).first().sourceCode();
        QVERIFY(source.startsWith(u"window.__redConfig = {\"mode\":\"desktop\"}"_s));
        QVERIFY(source.contains(u"tv/h5vcc"_s) == false);
        bundle.installBootstrap({{u"mode"_s, u"tv"_s}}, AppMode::Tv);
        QCOMPARE(profile.scripts()->count(), 1); // replaced, not duplicated
        QVERIFY(profile.scripts()
                    ->find(u"red:bootstrap"_s)
                    .first()
                    .sourceCode()
                    .contains(u"name:     tv/h5vcc"_s));
        bundle.remove(u"bootstrap"_s);
        QCOMPARE(profile.scripts()->count(), 0);
    }
};

int main(int argc, char* argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    TestWebScripts test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_web_scripts.moc"
