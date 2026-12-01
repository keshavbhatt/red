#include "core/graphics_fallback.h"

#include <array>

namespace red::core {

bool isGraphicsInitFailure(const QString& message)
{
    // Curated so ordinary GPU chatter does not trigger a relaunch — each marker
    // is emitted by Qt/Chromium only when the backend genuinely failed to start.
    static constexpr std::array<QLatin1StringView, 8> kMarkers{
        QLatin1StringView("Failed to create platform opengl context"),
        QLatin1StringView("Failed to create OpenGL context"),
        QLatin1StringView("Failed to initialize graphics backend"),
        QLatin1StringView("Failed to create RHI"),
        QLatin1StringView("Failed to create QRhi"),
        QLatin1StringView("eglInitialize failed"),
        QLatin1StringView("Could not initialize GLX"),
        QLatin1StringView("Failed to create OpenGL context for format"),
    };
    for (const QLatin1StringView marker : kMarkers) {
        if (message.contains(marker, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

bool isGbmVulkanFallback(const QString& message)
{
    // Chromium/ozone emits this on the NVIDIA driver under Wayland when it cannot
    // allocate GBM buffers; the Vulkan fallback then renders the page black.
    return message.contains(QLatin1StringView("GBM is not supported"), Qt::CaseInsensitive);
}

bool shouldRetryUnderXcb(QLatin1StringView platformName, bool alreadyRetried, bool failureSeen)
{
    return failureSeen && !alreadyRetried && platformName == QLatin1StringView("wayland");
}

bool x11DisplayReachable(const QString& display, const std::function<bool(const QString&)>& socketExists)
{
    const QString name = display.trimmed();
    if (name.isEmpty()) {
        return false;
    }
    const qsizetype colon = name.lastIndexOf(u':');
    if (colon < 0) {
        return false;
    }
    const QString host = name.left(colon);
    if (!host.isEmpty() && host != QLatin1StringView("unix")) {
        return true; // a remote server: only connecting would tell
    }
    // ":0.0" is display 0, screen 0.
    const QString number = name.mid(colon + 1).section(u'.', 0, 0);
    bool ok = false;
    const int n = number.toInt(&ok);
    if (!ok || n < 0) {
        return false;
    }
    return socketExists && socketExists(QStringLiteral("/tmp/.X11-unix/X%1").arg(n));
}

GraphicsRecovery graphicsRecovery(QLatin1StringView platformName, bool alreadyRetried, bool failureSeen,
                                  bool x11Reachable, bool softwareAlready)
{
    if (!shouldRetryUnderXcb(platformName, alreadyRetried, failureSeen)) {
        return GraphicsRecovery::None;
    }
    if (x11Reachable) {
        return GraphicsRecovery::RetryUnderXcb;
    }
    return softwareAlready ? GraphicsRecovery::None : GraphicsRecovery::SoftwareRendering;
}

} // namespace red::core
