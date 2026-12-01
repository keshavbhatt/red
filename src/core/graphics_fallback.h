#pragma once

#include <QLatin1StringView>
#include <QString>

#include <functional>

// One-shot fallback from a failed Wayland RHI/GPU init to the XCB platform
// (FEATURES S20). Pure decision helpers; the wiring lives in main().
namespace red::core {

/// True when a Qt/Chromium log line signals the graphics backend failed to
/// initialize (EGL/GLX/OpenGL/RHI). Matched by substring, case-insensitively.
[[nodiscard]] bool isGraphicsInitFailure(const QString& message);

/// True for the Chromium log line emitted on NVIDIA/Wayland when GBM buffers are
/// unavailable and it falls back to Vulkan rendering — which paints the web view
/// black while the GPU process stays healthy (issue #351). Not a hard init
/// failure, so detected separately; on Wayland it warrants one retry under
/// XWayland, where the NVIDIA driver renders correctly.
[[nodiscard]] bool isGbmVulkanFallback(const QString& message);

/// Relaunch under XCB only on Wayland, only once, and only if a graphics
/// failure was actually observed.
[[nodiscard]] bool shouldRetryUnderXcb(QLatin1StringView platformName, bool alreadyRetried, bool failureSeen);

/// True when DISPLAY names an X server this process can reach, so a relaunch
/// under XCB can start at all. An empty DISPLAY is unreachable: that is a
/// Wayland session inside a sandbox with no X11 socket (Flatpak's
/// fallback-x11), where the XCB platform plugin aborts at startup (issues #24,
/// #33). A local display (":0", "unix:0") needs its socket, asked through
/// `socketExists` with the path /tmp/.X11-unix/X<n>; a remote display is taken
/// on trust.
[[nodiscard]] bool x11DisplayReachable(const QString& display,
                                       const std::function<bool(const QString&)>& socketExists);

/// What to do about a graphics failure seen on Wayland.
enum class GraphicsRecovery {
    None,              ///< nothing seen, not Wayland, or already tried
    RetryUnderXcb,     ///< relaunch on XWayland
    SoftwareRendering, ///< no X server to fall back to: turn the GPU off and relaunch
};

/// One recovery per start: XWayland when an X server is reachable, otherwise
/// software rendering, unless the GPU is already off (nothing left to try).
[[nodiscard]] GraphicsRecovery graphicsRecovery(QLatin1StringView platformName, bool alreadyRetried,
                                                bool failureSeen, bool x11Reachable, bool softwareAlready);

} // namespace red::core
