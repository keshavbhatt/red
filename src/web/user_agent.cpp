#include "web/user_agent.h"

#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace red::web {

QString sanitizeUserAgent(const QString& defaultUserAgent)
{
    static const QRegularExpression kQtToken(u"\\s*QtWebEngine/[\\d.]+"_s);
    QString ua = defaultUserAgent;
    ua.remove(kQtToken);
    return ua.simplified();
}

QString firefoxUserAgent(const QDate& today)
{
    // Google's sign-in page turns away an old Firefox. Version 162 was current in December 2026, and
    // a new one comes every two weeks. Counting a little slower never names one that is not out yet.
    constexpr int kKnown = 162;
    constexpr int kDaysEach = 15;
    const qint64 since = QDate(2026, 12, 12).daysTo(today);
    const qint64 version = kKnown + std::max<qint64>(0, since / kDaysEach);
    return u"Mozilla/5.0 (X11; Linux x86_64; rv:%1.0) Gecko/20100101 Firefox/%1.0"_s.arg(version);
}

QString tvNavigatorUserAgent(const QString& appVersion)
{
    return u"Mozilla/5.0 (PS4; Leanback Shell) Cobalt/19.lts.0-qa; compatible; Red/"_s + appVersion;
}

QString tvWireUserAgent(const QString& appVersion)
{
    return u"Mozilla/5.0 (PS4; Leanback Shell) Cobalt/25.lts.40.1035033; compatible; Red/"_s + appVersion;
}

QString tvGenericUserAgent(const QString& appVersion)
{
    return u"Red/"_s + appVersion;
}

bool isGoogleSignInHost(const QString& host)
{
    const QString h = host.toLower();
    for (const auto base :
         {QLatin1StringView("accounts.google.com"), QLatin1StringView("accounts.youtube.com")}) {
        if (h == base || h.endsWith(u'.' + base)) {
            return true;
        }
    }
    return false;
}

QString signInUserAgent(core::SignInUserAgent choice, const QString& userOverride, const QString& engineDefault)
{
    if (!userOverride.trimmed().isEmpty()) {
        return {};
    }
    return choice == core::SignInUserAgent::Firefox ? firefoxUserAgent() : sanitizeUserAgent(engineDefault);
}

QString effectiveUserAgent(const QString& engineDefault, const QString& userOverride, core::AppMode mode,
                           const QString& appVersion)
{
    const QString trimmed = userOverride.trimmed();
    if (!trimmed.isEmpty()) {
        return trimmed;
    }
    if (mode == core::AppMode::Tv) {
        return tvNavigatorUserAgent(appVersion);
    }
    return engineDefault.simplified();
}

} // namespace red::web
