// SPDX-License-Identifier: LGPL-2.1-or-later
// Progress timer scaling/lifecycle and motion-preference tracking, split
// out of tst_winui3surfaces.cpp per the 60 KB test-size ratchet. Test
// function names stay stable so the DPI reruns in tests/CMakeLists.txt keep
// working.
#include <winui3style/winui3style.h>

#include <QCoreApplication>
#include <QProgressBar>
#include <QTest>
#include <QTimer>
#include <QWidget>

#include "winui3testhelpers.h"

class WinUI3ProgressTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void progressTimerScalingAndLifecycle();
    void visibleProgressTracksMotionPreference();
};

void WinUI3ProgressTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3ProgressTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3ProgressTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

void WinUI3ProgressTest::progressTimerScalingAndLifecycle()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QWidget host;
    host.resize(420, 420);
    QList<QProgressBar *> bars;
    for (int i = 0; i < 100; ++i) {
        auto *bar = new QProgressBar(&host);
        bar->setRange(0, 0);
        bar->setGeometry((i % 10) * 42, (i / 10) * 42, 40, 24);
        bars.append(bar);
    }
    host.show();
    QCoreApplication::processEvents();

    const auto timers = style->findChildren<QTimer *>(QStringLiteral("_winui_progress_timer"),
                                                      Qt::FindDirectChildrenOnly);
    QCOMPARE(timers.size(), 1);
    auto *timer = timers.constFirst();
    QVERIFY(timer->isActive());
    for (QProgressBar *bar : bars) {
        QVERIFY(!bar->findChild<QTimer *>(QStringLiteral("_winui_progress_timer"),
                                          Qt::FindDirectChildrenOnly));
    }

    host.hide();
    QCoreApplication::processEvents();
    QVERIFY(!timer->isActive());
    host.show();
    QCoreApplication::processEvents();
    QVERIFY(timer->isActive());

    delete bars.takeLast();
    QVERIFY(timer->isActive());
    qDeleteAll(bars);
    bars.clear();
    QCoreApplication::processEvents();
    QVERIFY(!timer->isActive());
}

void WinUI3ProgressTest::visibleProgressTracksMotionPreference()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    if (!WinUI3::Style::animationsAllowed())
        QSKIP("Animation effects are disabled for this test session");
    QProgressBar bar;
    bar.setRange(0, 0);
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    auto *progress = style->findChild<QTimer *>(QStringLiteral("_winui_progress_timer"));
    auto *appearance =
            style->findChild<QTimer *>(QStringLiteral("_winui_system_appearance_watchdog"));
    QVERIFY(progress && appearance);
    QVERIFY(progress->isActive());
    {
        DisableAnimationsGuard disableMotion;
        QVERIFY(QMetaObject::invokeMethod(appearance, "timeout", Qt::DirectConnection));
        QVERIFY(!progress->isActive());
    }
    QVERIFY(QMetaObject::invokeMethod(appearance, "timeout", Qt::DirectConnection));
    QVERIFY(progress->isActive());
}

QTEST_MAIN(WinUI3ProgressTest)
#include "tst_winui3progress.moc"
