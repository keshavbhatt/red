#pragma once

#include "core/settings/settings.h"

#include <QDate>
#include <QString>

namespace red::web {

/// Qt WebEngine's default user agent is a real Chrome UA with an extra
/// "QtWebEngine/x.y.z" token. This removes the token. It is no longer what
/// YouTube sees (see effectiveUserAgent); it remains for Google's sign-in
/// hosts when the user picks "Same as the app (Chrome)" there. Pure, unit-tested.
[[nodiscard]] QString sanitizeUserAgent(const QString& defaultUserAgent);

/// A current Firefox UA, sent on Google's sign-in hosts only: Google rejects
/// embedded Chrome ("This browser or app may not be secure") but accepts
/// Firefox (SignInUserAgent::Firefox, the default).
[[nodiscard]] QString firefoxUserAgent(const QDate& today = QDate::currentDate());
/// accounts.google.com, accounts.youtube.com and their subdomains.
[[nodiscard]] bool isGoogleSignInHost(const QString& host);
/// The User-Agent header for Google's sign-in hosts, empty for "no change"
/// (a user override applies everywhere). Firefox by default; the Chrome choice
/// is the engine's UA without the QtWebEngine token, which Google's sign-in
/// would otherwise turn away as an embedded browser.
[[nodiscard]] QString signInUserAgent(core::SignInUserAgent choice, const QString& userOverride,
                                      const QString& engineDefault);

/// TV mode (ADR-001, LESSONS V1): what `navigator.userAgent` reports inside
/// Leanback — an old Cobalt so YouTube does not assume Widevine.
[[nodiscard]] QString tvNavigatorUserAgent(const QString& appVersion);
/// TV mode: what www.youtube.com sees on the wire — a newer Cobalt for the
/// current UI. Set per request by the interceptor.
[[nodiscard]] QString tvWireUserAgent(const QString& appVersion);
/// TV mode: everything that is not www.youtube.com.
[[nodiscard]] QString tvGenericUserAgent(const QString& appVersion);

/// The profile UA for a mode: the override wins, then the TV navigator UA,
/// else the engine default exactly as the engine reports it, QtWebEngine token
/// included. YouTube attests the browser before it serves a video; a UA that
/// does not match the engine behind it (the token removed, a newer Chrome, a
/// Firefox) gets a failing attestation about every other session, and the
/// stream then stops a minute in (issues #29, #31, #34).
[[nodiscard]] QString effectiveUserAgent(const QString& engineDefault, const QString& userOverride,
                                         core::AppMode mode, const QString& appVersion);

} // namespace red::web
