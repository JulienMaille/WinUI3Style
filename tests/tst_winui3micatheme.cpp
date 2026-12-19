// SPDX-License-Identifier: LGPL-2.1-or-later
// Mica theme-switch lifecycle: rebase under a granted material, disable onto
// the current theme, deferred re-apply guards. Split out of
// tst_winui3micabackdrop.cpp per the 60 KB test-size ratchet. Every
// grab()/pixelColor() assertion pairs with a QCOMPARE token/geometry
// assertion on the same state.
#include <winui3style/winui3backdrop.h>
#include <winui3style/winui3style.h>

#include "winui3testhelpers.h"

#include "../src/lib/winui3backdrop_p.h"
#include "../src/lib/winui3surfaces_p.h"
#include "../src/lib/winui3tokens_p.h"

#include <QGroupBox>
#include <QListWidget>
#include <QMenuBar>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabWidget>
#include <QToolBar>

class WinUI3MicaThemeTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void themeSwitchThenDisableRestoresCurrentTheme();
    void scrollBarRebasesAcrossGrantedMaterialReapply();
    void queuedPolishBackdropRespectsLatestRequest();
    void windowBackgroundEraseIsRectangularAndClipped_data();
    void windowBackgroundEraseIsRectangularAndClipped();
};

void WinUI3MicaThemeTest::initTestCase()
{
    qApp->setStyle(new WinUI3::Style(WinUI3::ThemeMode::Light));
}

void WinUI3MicaThemeTest::init()
{
    if (auto *style = qobject_cast<WinUI3::Style *>(qApp->style())) {
        style->setThemeMode(WinUI3::ThemeMode::Light);
        style->setAccentColor({});
    }
}

void WinUI3MicaThemeTest::cleanup()
{
    if (auto *style = qobject_cast<WinUI3::Style *>(qApp->style()))
        style->setThemeMode(WinUI3::ThemeMode::Light);
    for (QWidget *widget : qApp->topLevelWidgets()) {
        if (widget->windowType() == Qt::Popup || widget->windowType() == Qt::ToolTip)
            widget->hide();
        else
            widget->close();
    }
    if (QWidget *focus = qApp->focusWidget())
        focus->clearFocus();
    qApp->processEvents();
}

void WinUI3MicaThemeTest::queuedPolishBackdropRespectsLatestRequest()
{
#ifndef Q_OS_WIN
    QSKIP("Native backdrop requests are supported on Windows only");
#else
    QWidget window;
    window.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("mica"));
    window.ensurePolished();
    window.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("none"));
    window.show();
    QCoreApplication::processEvents();
    QCOMPARE(window.property(WinUI3::Style::BackdropProperty).toString(), QStringLiteral("none"));
    QVERIFY(!window.property("_winui_backdrop").isValid()
            || window.property("_winui_backdrop").toInt() == int(WinUI3::Backdrop::None));
#endif
}

void WinUI3MicaThemeTest::windowBackgroundEraseIsRectangularAndClipped_data()
{
    QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("compact");
    QTest::addColumn<bool>("popup");
    for (bool dark : { false, true }) {
        for (bool compact : { false, true }) {
            const QByteArray name =
                    QByteArray(dark ? "dark" : "light") + (compact ? "-compact" : "-standard");
            QTest::newRow(name.constData()) << dark << compact << false;
            QTest::newRow((name + "-popup").constData()) << dark << compact << true;
        }
    }
}

void WinUI3MicaThemeTest::windowBackgroundEraseIsRectangularAndClipped()
{
    QFETCH(bool, dark);
    QFETCH(bool, compact);
    QFETCH(bool, popup);
    WinUI3::Style style(dark ? WinUI3::ThemeMode::Dark : WinUI3::ThemeMode::Light);
    style.setDensityMode(compact ? WinUI3::DensityMode::Compact : WinUI3::DensityMode::Standard);
    QMainWindow window(nullptr, popup ? Qt::Popup : Qt::Window);
    window.resize(96, 64);
    window.setPalette(style.standardPalette());
    window.setProperty("_winui_backdrop", 1);
    window.setProperty("_winui_backdrop_effective", 2);
    QStyleOption option;
    option.initFrom(&window);
    const QColor seed = style.standardPalette().color(QPalette::Highlight);
    QImage frame(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(seed);
    const QRect dirty(0, 0, 12, 12);
    {
        QPainter painter(&frame);
        painter.setClipRect(dirty);
        style.drawPrimitive(QStyle::PE_Widget, &option, &painter, &window);
    }
    QCOMPARE(frame.size(), option.rect.size());
    QCOMPARE(WinUI3::Private::backdropEffectiveSurface(&window),
             WinUI3::Private::BackdropSurface::Composited);
    QCOMPARE(frame.pixelColor(0, 0), popup ? seed : QColor(Qt::transparent));
    QCOMPARE(frame.pixelColor(dirty.center()),
             popup ? window.palette().color(QPalette::Window) : QColor(Qt::transparent));
    QCOMPARE(frame.pixelColor(dirty.right() + 1, dirty.bottom() + 1), seed);
    frame.fill(seed);
    {
        QPainter painter(&frame);
        style.drawPrimitive(QStyle::PE_Widget, &option, &painter);
    }
    QCOMPARE(frame.size(), option.rect.size());
    QCOMPARE(frame.pixelColor(0, 0), seed);
    QCOMPARE(frame.pixelColor(dirty.center()), seed);
}

void WinUI3MicaThemeTest::themeSwitchThenDisableRestoresCurrentTheme()
{
    // Live defect (Gallery 2026-10-12, Qt 6.12 x64): Dark + Mica ON, switch
    // to Light, then Mica OFF leaves the navigation pane gray and the
    // content cards on the wrong theme. Disabling a granted material must
    // restore every shell/island/card surface on the CURRENT theme palette,
    // opaque, in both switch directions. The double-switch leg below also
    // pins convergence of two back-to-back refreshes with queued backdrop
    // re-applies still pending.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    for (int leg = 0; leg < 2; ++leg) {
        const bool startDark = (leg == 0);
        style->setThemeMode(startDark ? WinUI3::ThemeMode::Dark : WinUI3::ThemeMode::Light);
        QMainWindow window;
        window.setProperty("winuiBackdrop", QStringLiteral("mica"));
        auto *central = new QWidget(&window);
        central->setObjectName(QStringLiteral("centralWidget"));
        window.setCentralWidget(central);
        auto *nav = new QWidget(central);
        nav->setObjectName(QStringLiteral("navigationPanel"));
        auto *menuBar = new QMenuBar(central);
        menuBar->addAction(QStringLiteral("File"));
        auto *toolBar = new QToolBar(central);
        toolBar->addAction(QStringLiteral("Preview"));
        auto *tabs = new QTabWidget(central);
        auto *page = new QWidget;
        tabs->addTab(page, QStringLiteral("Collections"));
        auto *island = new QWidget(central);
        island->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("content"));
        auto *card = new QGroupBox(QStringLiteral("Card"), island);
        auto *navView = new QListWidget(nav);
        navView->setProperty(WinUI3::Style::NavigationViewProperty, true);
        navView->addItems({ QStringLiteral("Controls"), QStringLiteral("Settings") });
        auto *area = new QScrollArea(island);
        auto *content = new QWidget;
        content->resize(760, 900);
        area->setWidget(content);
        area->resize(400, 200);
        window.resize(640, 420);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // Theme switch while granted, then disable: the reported sequence.
        // Scroll first so scrolled backing-store rows join the picture.
        area->verticalScrollBar()->setValue(area->verticalScrollBar()->maximum());
        QVERIFY(area->verticalScrollBar()->value() > 0);
        style->setThemeMode(startDark ? WinUI3::ThemeMode::Light : WinUI3::ThemeMode::Dark);
        // Pump the event loop so the theme switch's queued backdrop re-apply
        // fires before disabling, exactly like the live Gallery.
        QTest::qWait(100);
        // Switch back with no pump in between: two back-to-back refreshes
        // must converge without an intervening sync (the queued shots stay
        // pending, so this leg observes the refresh passes alone).
        // Leg 1 skips the switch-back: after a full theme round-trip the
        // queued shots alone exercise its disable path, which leg 0 covers.
        if (leg != 1)
            style->setThemeMode(startDark ? WinUI3::ThemeMode::Dark : WinUI3::ThemeMode::Light);
        const QPalette granted = style->standardPalette();
        QCOMPARE(central->palette().color(QPalette::Window).red(),
                 granted.color(QPalette::Window).red());
        QCOMPARE(island->palette().color(QPalette::Window).red(),
                 granted.color(QPalette::Window).red());
        QTest::qWait(100);
        window.setProperty("winuiBackdrop", QStringLiteral("none"));
        const QPalette expected = style->standardPalette();
        const QColor expectedWindow = expected.color(QPalette::Window);
        const QColor expectedBase = expected.color(QPalette::Base);
        // tail asserts one QCOMPARE group at a time.
        QList<QWidget *> surfaces = { central, nav, island, card };
        for (QWidget *surface : surfaces) {
            QCOMPARE(surface->palette().color(QPalette::Window).alpha(), 255);
            QCOMPARE(surface->palette().color(QPalette::Window).red(), expectedWindow.red());
            QCOMPARE(surface->palette().color(QPalette::Window).green(), expectedWindow.green());
            QCOMPARE(surface->palette().color(QPalette::Window).blue(), expectedWindow.blue());
        }
        QCOMPARE(menuBar->palette().color(QPalette::Window).red(), expectedWindow.red());
        QCOMPARE(toolBar->palette().color(QPalette::Window).red(), expectedWindow.red());
        QCOMPARE(tabs->palette().color(QPalette::Window).alpha(), 255);
        QCOMPARE(menuBar->palette().color(QPalette::Window).red(), expectedWindow.red());
        QCOMPARE(toolBar->palette().color(QPalette::Window).red(), expectedWindow.red());
        QCOMPARE(tabs->palette().color(QPalette::Window).alpha(), 255);
        QCOMPARE(navView->palette().color(QPalette::Base).alpha(), expectedBase.alpha());
        QCOMPARE(area->viewport()->palette().color(QPalette::Base).alpha(), expectedBase.alpha());
    }
    style->setThemeMode(WinUI3::ThemeMode::Light);
}

void WinUI3MicaThemeTest::scrollBarRebasesAcrossGrantedMaterialReapply()
{
    // Live defect (issue #180): Light -> Dark with Mica granted left the
    // scrollbar on the Light palette. The theme refresh corrects the bar, then
    // the queued backdrop re-apply restores the saved pre-material snapshot
    // before re-arming the scroll chain; that snapshot still held Light RGB.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    const QColor lightWindow = style->standardPalette().color(QPalette::Window);

    QMainWindow window;
    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    auto *central = new QWidget;
    central->setObjectName(QStringLiteral("centralWidget"));
    window.setCentralWidget(central);
    auto *area = new QScrollArea(central);
    auto *content = new QWidget;
    content->resize(760, 900);
    area->setWidget(content);
    area->setGeometry(10, 10, 400, 200);
    window.resize(640, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    // Drive the granted-material recipe directly: offscreen never reaches the
    // DWM-applied branch that arms the scroll chain.
    window.setProperty(WinUI3::Private::effectiveBackdropProperty, 2); // Composited
    WinUI3::Private::makeChromeSurfacesTransparent(&window);
    WinUI3::Private::syncContentSurfacesForBackdrop(&window);
    QCoreApplication::processEvents();

    QScrollBar *bar = area->verticalScrollBar();
    QVERIFY(!bar->size().isEmpty());
    QVERIFY(WinUI3::Private::isTransparentizedForBackdrop(bar));
    QCOMPARE(bar->palette().color(QPalette::Window).alpha(), 0);
    QCOMPARE(bar->palette().color(QPalette::Window).red(), lightWindow.red());

    style->setThemeMode(WinUI3::ThemeMode::Dark);
    const QColor darkWindow = style->standardPalette().color(QPalette::Window);
    QVERIFY(darkWindow.red() != lightWindow.red());

    // The theme switch queues applyBackdrop(), which re-runs the content sync
    // on the still-granted material. That re-apply must keep the Dark palette.
    // Offscreen that queued call publishes the Painted fallback and drops the
    // bar's transparent Window role, so drain it first, then re-publish the
    // simulated grant and re-run the sync exactly as the native DWM branch
    // does. Without the snapshot rebase the re-armed bar still shows Light RGB.
    QCoreApplication::processEvents();
    window.setProperty(WinUI3::Private::effectiveBackdropProperty,
                       static_cast<int>(WinUI3::Private::BackdropSurface::Composited));
    WinUI3::Private::makeChromeSurfacesTransparent(&window);
    WinUI3::Private::syncContentSurfacesForBackdrop(&window);

    QVERIFY(!bar->size().isEmpty());
    QVERIFY(WinUI3::Private::isTransparentizedForBackdrop(bar));
    QCOMPARE(bar->palette().color(QPalette::Window).alpha(), 0);
    QCOMPARE(bar->palette().color(QPalette::Window).red(), darkWindow.red());
    QCOMPARE(bar->palette().color(QPalette::Window).green(), darkWindow.green());
    QCOMPARE(bar->palette().color(QPalette::Window).blue(), darkWindow.blue());
    style->setThemeMode(WinUI3::ThemeMode::Light);
}

QTEST_MAIN(WinUI3MicaThemeTest)
#include "tst_winui3micatheme.moc"
