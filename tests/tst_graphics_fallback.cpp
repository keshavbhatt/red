#include "core/graphics_fallback.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace red::core;

class TestGraphicsFallback : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void detectsRealFailures_data()
    {
        QTest::addColumn<QString>("message");
        QTest::addColumn<bool>("isFailure");
        QTest::newRow("egl") << u"eglInitialize failed"_s << true;
        QTest::newRow("opengl ctx") << u"Failed to create OpenGL context"_s << true;
        QTest::newRow("rhi") << u"Failed to create RHI"_s << true;
        QTest::newRow("backend") << u"Failed to initialize graphics backend for OpenGL"_s << true;
        QTest::newRow("case") << u"FAILED TO CREATE OPENGL CONTEXT"_s << true;
        QTest::newRow("normal gpu log") << u"Using GPU rasterization"_s << false;
        QTest::newRow("unrelated") << u"WebSocket connected"_s << false;
        QTest::newRow("empty") << QString() << false;
    }

    void detectsRealFailures()
    {
        QFETCH(QString, message);
        QFETCH(bool, isFailure);
        QCOMPARE(isGraphicsInitFailure(message), isFailure);
    }

    void detectsGbmVulkanFallback_data()
    {
        QTest::addColumn<QString>("message");
        QTest::addColumn<bool>("isFallback");
        QTest::newRow("nvidia gbm") << u"GBM is not supported with the current configuration. "
                                       "Fallback to Vulkan rendering in Chromium."_s
                                    << true;
        QTest::newRow("case") << u"gbm IS NOT SUPPORTED"_s << true;
        QTest::newRow("normal gpu log") << u"Using GPU rasterization"_s << false;
        QTest::newRow("real failure") << u"eglInitialize failed"_s << false;
        QTest::newRow("empty") << QString() << false;
    }

    void detectsGbmVulkanFallback()
    {
        QFETCH(QString, message);
        QFETCH(bool, isFallback);
        QCOMPARE(isGbmVulkanFallback(message), isFallback);
    }

    void retriesOnlyOnWaylandOnceAfterFailure()
    {
        QCOMPARE(shouldRetryUnderXcb("wayland"_L1, false, true), true);
        QCOMPARE(shouldRetryUnderXcb("wayland"_L1, true, true), false);   // already retried
        QCOMPARE(shouldRetryUnderXcb("wayland"_L1, false, false), false); // no failure seen
        QCOMPARE(shouldRetryUnderXcb("xcb"_L1, false, true), false);      // not Wayland
    }

    void x11Reachability_data()
    {
        QTest::addColumn<QString>("display");
        QTest::addColumn<bool>("socketPresent");
        QTest::addColumn<bool>("reachable");
        QTest::newRow("unset, as in a Flatpak without the X11 socket") << QString() << true << false;
        QTest::newRow("local with socket") << u":0"_s << true << true;
        QTest::newRow("local with screen") << u":1.0"_s << true << true;
        QTest::newRow("unix prefix") << u"unix:0"_s << true << true;
        QTest::newRow("local, socket missing") << u":0"_s << false << false;
        QTest::newRow("remote host") << u"example.org:10.0"_s << false << true;
        QTest::newRow("garbage") << u"wayland-0"_s << true << false;
        QTest::newRow("no number") << u":"_s << true << false;
    }

    void x11Reachability()
    {
        QFETCH(QString, display);
        QFETCH(bool, socketPresent);
        QFETCH(bool, reachable);
        QString asked;
        const bool got = x11DisplayReachable(display, [&](const QString& path) {
            asked = path;
            return socketPresent;
        });
        QCOMPARE(got, reachable);
        if (display == u":1.0"_s) {
            QCOMPARE(asked, u"/tmp/.X11-unix/X1"_s);
        }
    }

    void recoveryPrefersXWaylandThenSoftware()
    {
        using R = GraphicsRecovery;
        QCOMPARE(graphicsRecovery("wayland"_L1, false, true, true, false), R::RetryUnderXcb);
        // No X server: XCB would abort at startup (issues #24, #33).
        QCOMPARE(graphicsRecovery("wayland"_L1, false, true, false, false), R::SoftwareRendering);
        // GPU already off and still failing: nothing left to try, no relaunch loop.
        QCOMPARE(graphicsRecovery("wayland"_L1, false, true, false, true), R::None);
        QCOMPARE(graphicsRecovery("wayland"_L1, true, true, false, false), R::None);
        QCOMPARE(graphicsRecovery("wayland"_L1, false, false, true, false), R::None);
        QCOMPARE(graphicsRecovery("xcb"_L1, false, true, true, false), R::None);
    }
};

QTEST_MAIN(TestGraphicsFallback)
#include "tst_graphics_fallback.moc"
