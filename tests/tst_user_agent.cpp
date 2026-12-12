#include "web/user_agent.h"

#include <QTest>

using namespace Qt::StringLiterals;
using red::web::effectiveUserAgent;
using red::web::sanitizeUserAgent;

class TestUserAgent : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theFirefoxNameStaysCurrent()
    {
        QVERIFY(red::web::firefoxUserAgent(QDate(2026, 12, 12)).endsWith(u"rv:162.0) Gecko/20100101 Firefox/162.0"_s));
        QVERIFY(red::web::firefoxUserAgent(QDate(2020, 1, 1)).endsWith(u"Firefox/162.0"_s));
        QVERIFY(red::web::firefoxUserAgent(QDate(2027, 12, 31)).endsWith(u"Firefox/187.0"_s));
    }

    void stripsQtWebEngineToken()
    {
        const QString in = u"Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
                           "QtWebEngine/6.11.1 Chrome/130.0.6723.192 Safari/537.36"_s;
        const QString out = sanitizeUserAgent(in);
        QVERIFY(!out.contains(u"QtWebEngine"_s));
        QVERIFY(out.contains(u"Chrome/130.0.6723.192"_s));
        QVERIFY(!out.contains(u"  "_s));
    }

    void leavesPlainChromeUntouched()
    {
        const QString in = u"Mozilla/5.0 (X11; Linux x86_64) Chrome/130.0.0.0 Safari/537.36"_s;
        QCOMPARE(sanitizeUserAgent(in), in);
    }

    void overrideWins()
    {
        using red::core::AppMode;
        using red::core::SignInUserAgent;
        QCOMPARE(
            effectiveUserAgent(u"engine QtWebEngine/6.11.1"_s, u"  custom  "_s, AppMode::Desktop, u"10"_s),
            u"custom"_s);
        QVERIFY(effectiveUserAgent(u"engine"_s, QString(), AppMode::Tv, u"10"_s).contains(u"Cobalt/19"_s));
        // Music mode is the desktop site's sibling: same identity, never Cobalt.
        QCOMPARE(effectiveUserAgent(u"engine QtWebEngine/6.11.1"_s, QString(), AppMode::Music, u"10"_s),
                 effectiveUserAgent(u"engine QtWebEngine/6.11.1"_s, QString(), AppMode::Desktop, u"10"_s));
        // The Firefox identity is a per-host header, never the profile UA.
        const QString engine = u"engine QtWebEngine/6.11.1 Chrome/140.0.0.0"_s;
        QVERIFY(red::web::signInUserAgent(SignInUserAgent::Firefox, QString(), engine).contains(u"Firefox/"_s));
        // "Same as the app (Chrome)": Google's sign-in turns the QtWebEngine token away.
        QCOMPARE(red::web::signInUserAgent(SignInUserAgent::Chrome, QString(), engine),
                 u"engine Chrome/140.0.0.0"_s);
        QVERIFY(red::web::signInUserAgent(SignInUserAgent::Firefox, u"custom"_s, engine).isEmpty());
        QVERIFY(red::web::signInUserAgent(SignInUserAgent::Chrome, u"custom"_s, engine).isEmpty());
        QVERIFY(red::web::isGoogleSignInHost(u"accounts.google.com"_s));
        QVERIFY(red::web::isGoogleSignInHost(u"accounts.youtube.com"_s));
        QVERIFY(!red::web::isGoogleSignInHost(u"www.youtube.com"_s));
        QVERIFY(!red::web::isGoogleSignInHost(u"myaccounts.google.com"_s));
        QVERIFY(red::web::tvWireUserAgent(u"10"_s).contains(u"Cobalt/25"_s));
        QCOMPARE(red::web::tvGenericUserAgent(u"10.0.0"_s), u"Red/10.0.0"_s);
    }

    // YouTube gets the engine's own user agent, token and all: one that does
    // not match the engine fails YouTube's attestation about every other
    // session and the video stops a minute in (issues #29, #31, #34).
    void emptyOverrideFallsBackToTheEngineDefault()
    {
        QCOMPARE(effectiveUserAgent(u"engine  QtWebEngine/6.11.1 Chrome/140.0.0.0"_s, u"   "_s,
                                    red::core::AppMode::Desktop, u"10"_s),
                 u"engine QtWebEngine/6.11.1 Chrome/140.0.0.0"_s);
    }
};

QTEST_GUILESS_MAIN(TestUserAgent)
#include "tst_user_agent.moc"
