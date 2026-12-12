// SPDX-License-Identifier: LGPL-2.1-or-later
// Splitter contracts split from tst_winui3menus.cpp to respect the 60 KB cap.
#include <winui3style/winui3style.h>

#include "../src/lib/winui3tokens_p.h"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QDockWidget>
#include <QEvent>
#include <QMainWindow>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QRect>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOption>
#include <QStyleOptionSlider>
#include <QSplitter>
#include <QToolBar>
#include <QToolButton>
#include <QTextEdit>
#include <QTest>
#include <QWidget>
#include <QtMath>

#include "winui3testhelpers.h"

class WinUI3SplitterTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void splitterHandleContract();
    void splitterGripHoverOnlyOnHandle();
    void toolBarGripHoverFromButton();
    void splitterGripPixelAlignment();
    void splitterUsesDividerBrush();
    void dockResizeHandleHoverUsesAccent();
};

void WinUI3SplitterTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3SplitterTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3SplitterTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

void WinUI3SplitterTest::splitterHandleContract()
{
    ExposedSplitter splitter(Qt::Horizontal);
    splitter.addWidget(new QLabel(QStringLiteral("Left")));
    splitter.addWidget(new QLabel(QStringLiteral("Right")));
    splitter.resize(420, 120);
    splitter.show();
    auto *handle = splitter.handle(1);
    QVERIFY(handle);
    QCOMPARE(handle->width(), 6);

    // The offscreen platform may report the synthetic cursor over a newly
    // shown handle. Establish a known rest state before testing the explicit
    // Enter transition; otherwise the controller can legitimately ignore a
    // duplicate Enter and leave the frame registry at its initial value.
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(handle, &leave);
    QTRY_VERIFY(frameReal(handle, "_winui_hover_progress") < 0.01);
    QEvent enter(QEvent::Enter);
    QCoreApplication::sendEvent(handle, &enter);
    QTRY_VERIFY(frameReal(handle, "_winui_hover_progress") > 0.0);
    QTRY_VERIFY(frameReal(handle, "_winui_hover_progress") > 0.99);

    const QList<int> beforeDrag = splitter.sizes();
    const QPoint handleCenter = handle->rect().center();
    QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, handleCenter);
    QTest::mouseMove(handle, handleCenter + QPoint(60, 0), 20);
    QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, handleCenter + QPoint(60, 0));
    QVERIFY(splitter.sizes().at(0) > beforeDrag.at(0));
    splitter.moveSplitter(-1000, 1);
    QVERIFY(splitter.sizes().at(0) >= 0);
    splitter.moveSplitter(splitter.width() + 1000, 1);
    QVERIFY(splitter.sizes().at(1) >= 0);

    ExposedSplitter vertical(Qt::Vertical);
    vertical.addWidget(new QLabel(QStringLiteral("Top")));
    vertical.addWidget(new QLabel(QStringLiteral("Bottom")));
    vertical.resize(180, 300);
    vertical.show();
    auto *verticalHandle = vertical.handle(1);
    QVERIFY(verticalHandle);
    QCOMPARE(verticalHandle->height(), 6);
    const QList<int> beforeVerticalDrag = vertical.sizes();
    const QPoint verticalCenter = verticalHandle->rect().center();
    QTest::mousePress(verticalHandle, Qt::LeftButton, Qt::NoModifier, verticalCenter);
    QTest::mouseMove(verticalHandle, verticalCenter + QPoint(0, 45), 20);
    QTest::mouseRelease(verticalHandle, Qt::LeftButton, Qt::NoModifier,
                        verticalCenter + QPoint(0, 45));
    QVERIFY(vertical.sizes().at(0) > beforeVerticalDrag.at(0));
    vertical.moveSplitter(-1000, 1);
    QVERIFY(vertical.sizes().at(0) >= 0);
    vertical.moveSplitter(vertical.height() + 1000, 1);
    QVERIFY(vertical.sizes().at(1) >= 0);
}

void WinUI3SplitterTest::splitterGripHoverOnlyOnHandle()
{
    // Live defect: hovering either pane lit the splitter grip with the
    // hover color. Mechanism: entering a pane fires Enter on the splitter
    // (ancestor), so the splitter-wide hover frame rises and CE_Splitter
    // paints from it. The grip must key off the pointer being over the
    // handle rect itself. The dock resize grip shares the helper, so the
    // same pane-hover check runs against the dock separator.
    ExposedSplitter splitter(Qt::Horizontal);
    auto *left = new QTextEdit(QStringLiteral("Left"));
    auto *right = new QTextEdit(QStringLiteral("Right"));
    splitter.addWidget(left);
    splitter.addWidget(right);
    splitter.resize(420, 120);
    splitter.show();
    QVERIFY(QTest::qWaitForWindowExposed(&splitter));
    auto *handle = splitter.handle(1);
    QVERIFY(handle);

    const auto t = WinUI3::Private::tokens(handle->palette());
    const QColor background = handle->palette().color(QPalette::Window);
    const auto distance = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };
    QColor restComposite =
            WinUI3::Private::mix(background, t.splitterStrokeHover, t.splitterStrokeHover.alphaF());
    restComposite.setAlpha(255);
    QColor accentComposite = WinUI3::Private::mix(background, t.accentFill, t.accentFill.alphaF());
    accentComposite.setAlpha(255);
    const auto gripPixel = [&]() {
        const QImage image = handle->grab().toImage();
        return image.pixelColor(image.width() / 2, image.height() / 2);
    };

    // Known rest state: no widget currently entered.
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(handle, &leave);
    QCoreApplication::sendEvent(&splitter, &leave);
    QCoreApplication::sendEvent(left, &leave);
    QTRY_VERIFY(frameReal(&splitter, "_winui_hover_progress") < 0.01);
    QTRY_VERIFY(frameReal(handle, "_winui_hover_progress") < 0.01);
    QVERIFY2(distance(gripPixel(), restComposite) <= 12, "rest grip");

    // Hovering a pane raises the splitter-wide hover frame (the live
    // mechanism); the grip must nevertheless stay at rest.
    QTest::mouseMove(left, left->rect().center());
    QTRY_VERIFY(frameReal(&splitter, "_winui_hover_progress") > 0.99);
    QVERIFY2(distance(gripPixel(), restComposite) <= 12,
             qPrintable(QStringLiteral("pane-hover grip %1 vs rest %2 (accent %3)")
                                .arg(gripPixel().name(), restComposite.name(),
                                     accentComposite.name())));

    // Hovering the handle itself reaches accent.
    QTest::mouseMove(handle, handle->rect().center());
    QTRY_VERIFY(frameReal(handle, "_winui_hover_progress") > 0.99);
    QVERIFY2(distance(gripPixel(), accentComposite) <= 12,
             qPrintable(QStringLiteral("handle-hover grip %1 vs accent %2")
                                .arg(gripPixel().name(), accentComposite.name())));

    // The dock resize grip shares the helper: hovering dock content must
    // not light the separator grip either.
    QMainWindow host;
    host.setCentralWidget(new QLabel(QStringLiteral("Center")));
    auto *dock = new QDockWidget(QStringLiteral("Inspector"), &host);
    dock->setWidget(new QLabel(QStringLiteral("Dock content")));
    dock->setMinimumWidth(180);
    host.addDockWidget(Qt::RightDockWidgetArea, dock);
    host.resize(800, 300);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    const int sepX = host.width() - dock->width() - 3;
    QVERIFY(sepX > 2);
    const auto dockGripBest = [&]() {
        const QImage image = host.grab().toImage();
        int bestRest = 1000000;
        int bestAccent = 1000000;
        for (int y = 30; y < image.height() - 10; ++y) {
            for (int x = qMax(0, sepX - 2); x <= qMin(image.width() - 1, sepX + 8); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                bestRest = qMin(bestRest, distance(pixel, restComposite));
                bestAccent = qMin(bestAccent, distance(pixel, accentComposite));
            }
        }
        return qMakePair(bestRest, bestAccent);
    };
    QTest::mouseMove(dock->widget(), dock->widget()->rect().center());
    QTest::qWait(400);
    const auto dockBest = dockGripBest();
    QVERIFY2(dockBest.first < dockBest.second,
             "dock grip lit by content hover (closer to accent than to rest)");
}

void WinUI3SplitterTest::toolBarGripHoverFromButton()
{
    // Live defect: approaching the grip from a toolbar button (from the
    // right) never lit it, while approaching from above/below did.
    // Mechanism: the grip paint is cursor-scoped to the handle rect, but
    // crossing from a button child onto the handle strip schedules no
    // repaint on the already-entered toolbar. Crossing the handle rect
    // must schedule a repaint; the painted color itself follows the
    // cursor check (existing toolBarHandlePaintsModernGrip contract).
    QMainWindow window;
    QToolBar &bar = *window.addToolBar(QStringLiteral("Bar"));
    bar.setMovable(true);
    bar.addAction(QStringLiteral("New"));
    bar.addAction(QStringLiteral("Save"));
    window.resize(480, 200);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QStyleOptionToolBar option;
    option.initFrom(&bar);
    option.features = QStyleOptionToolBar::Movable;
    option.state |= QStyle::State_Horizontal;
    const QRect handle = bar.style()->subElementRect(QStyle::SE_ToolBarHandle, &option, &bar);
    QVERIFY(handle.isValid());
    auto *button = bar.findChild<QToolButton *>();
    QVERIFY(button);

    const auto distance = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };
    const auto t = WinUI3::Private::tokens(option.palette);
    QColor under = option.palette.color(QPalette::Window);
    under.setAlpha(255);
    const auto composited = [&under](const QColor &over) {
        QColor result = WinUI3::Private::mix(under, over, over.alphaF());
        result.setAlpha(255);
        return result;
    };
    const QPoint center = bar.mapToGlobal(handle.center()) - window.mapToGlobal(QPoint());
    // Three-dot grip: match the closest ink near the center dot (AA-safe).
    const auto bestTo = [&](const QColor &expected) {
        const QImage image = window.grab().toImage();
        int best = 1000000;
        for (int dy = -3; dy <= 3; ++dy)
            for (int dx = -3; dx <= 3; ++dx)
                best = qMin(best,
                            distance(image.pixelColor(center.x() + dx, center.y() + dy), expected));
        return best;
    };

    struct PaintCounter final : QObject
    {
        int paints = 0;
        bool eventFilter(QObject *watched, QEvent *event) override
        {
            if (event->type() == QEvent::Paint)
                ++paints;
            return QObject::eventFilter(watched, event);
        }
    };
    PaintCounter counter;
    bar.installEventFilter(&counter);

    // Hover the button first and let the toolbar enter animation settle:
    // the grip rests while the pointer is over the button (either path).
    QTest::mouseMove(button, button->rect().center());
    QTest::qWait(400);
    QVERIFY2(bestTo(composited(t.splitterStrokeHover)) <= 12,
             qPrintable(QStringLiteral("button-hover grip vs rest %1")
                                .arg(composited(t.splitterStrokeHover).name())));

    // Cross from the button onto the handle strip inside the already
    // entered toolbar: a repaint of the toolbar must be scheduled.
    counter.paints = 0;
    const QPoint from = bar.mapFromGlobal(button->mapToGlobal(button->rect().center()));
    QHoverEvent crossing(QEvent::HoverMove, handle.center(), from);
    QCoreApplication::sendEvent(&bar, &crossing);
    QTest::qWait(100);
    QVERIFY2(counter.paints > 0, "crossing button->handle strip scheduled no toolbar repaint");

    // With the pointer actually over the handle, the grip reaches accent.
    QTest::mouseMove(&bar, handle.center());
    QTest::qWait(100);
    QVERIFY2(bestTo(composited(t.accentFill)) <= 12,
             qPrintable(QStringLiteral("handle-hover grip vs accent %1")
                                .arg(composited(t.accentFill).name())));
}

void WinUI3SplitterTest::splitterGripPixelAlignment()
{
    QSplitter splitter(Qt::Horizontal);
    splitter.addWidget(new QLabel(QStringLiteral("Left")));
    splitter.addWidget(new QLabel(QStringLiteral("Right")));

    const auto gripCenter = [&splitter](const QRect &rect, bool horizontal, qreal dpr) {
        constexpr int logicalWidth = 180;
        constexpr int logicalHeight = 140;
        QImage image(qCeil(logicalWidth * dpr), qCeil(logicalHeight * dpr),
                     QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dpr);
        image.fill(Qt::transparent);
        QStyleOption option;
        option.initFrom(&splitter);
        option.rect = rect;
        option.state = QStyle::State_Enabled;
        if (horizontal)
            option.state |= QStyle::State_Horizontal;
        {
            QPainter painter(&image);
            splitter.style()->drawControl(QStyle::CE_Splitter, &option, &painter,
                                          splitter.handle(1));
        }
        qreal weighted = 0.0;
        qreal weight = 0.0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const qreal alpha = qAlpha(image.pixel(x, y));
                weighted += alpha * (horizontal ? x + 0.5 : y + 0.5);
                weight += alpha;
            }
        }
        const qreal actual = weight > 0.0 ? weighted / weight : -1.0;
        const qreal logicalCenter =
                horizontal ? QRectF(rect).center().x() : QRectF(rect).center().y();
        const qreal expected = qRound(logicalCenter * dpr - 0.5) + 0.5;
        return qMakePair(actual, expected);
    };

    for (const qreal dpr : { 1.0, 1.25, 1.5, 2.0 }) {
        for (const bool horizontal : { true, false }) {
            const QRect even = horizontal ? QRect(20, 20, 6, 100) : QRect(20, 20, 100, 6);
            const QRect odd = horizontal ? QRect(21, 21, 7, 99) : QRect(21, 21, 99, 7);
            const auto evenCenter = gripCenter(even, horizontal, dpr);
            const auto oddCenter = gripCenter(odd, horizontal, dpr);
            QVERIFY2(evenCenter.first >= 0.0,
                     qPrintable(QStringLiteral("DPR %1 %2 even empty")
                                        .arg(dpr)
                                        .arg(horizontal ? "H" : "V")));
            QVERIFY2(oddCenter.first >= 0.0,
                     qPrintable(QStringLiteral("DPR %1 %2 odd empty")
                                        .arg(dpr)
                                        .arg(horizontal ? "H" : "V")));
            QVERIFY2(qAbs(evenCenter.first - evenCenter.second) < 0.75,
                     qPrintable(QStringLiteral("DPR %1 %2 even=%3 expected=%4")
                                        .arg(dpr)
                                        .arg(horizontal ? "H" : "V")
                                        .arg(evenCenter.first)
                                        .arg(evenCenter.second)));
            QVERIFY2(qAbs(oddCenter.first - oddCenter.second) < 0.75,
                     qPrintable(QStringLiteral("DPR %1 %2 odd=%3 expected=%4")
                                        .arg(dpr)
                                        .arg(horizontal ? "H" : "V")
                                        .arg(oddCenter.first)
                                        .arg(oddCenter.second)));
        }
    }
}

void WinUI3SplitterTest::splitterUsesDividerBrush()
{
    // Issue #272: a QSplitter beside a scrolling text view showed two identical
    // hairlines because the grip reused the ScrollBar thumb's
    // ControlStrongFillColorDefaultBrush. Test the mechanism: the rendered
    // splitter rests on the pinned divider token, reaches accent on hover
    // (the shared splitter/dock grip language), and differs from the
    // pinned thumb ink in both themes.
    QSplitter splitter(Qt::Horizontal);
    splitter.addWidget(new QLabel(QStringLiteral("Left")));
    splitter.addWidget(new QLabel(QStringLiteral("Right")));
    splitter.resize(420, 120);
    splitter.show();
    auto *handle = splitter.handle(1);
    QVERIFY(handle);
    QCOMPARE(handle->width(), 6);

    QScrollBar bar(Qt::Vertical);
    bar.setRange(0, 100);
    bar.setPageStep(20);
    bar.setValue(30);
    bar.resize(12, 300);
    bar.show();

    const auto distance = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };
    const auto darkestInk = [&distance](const QImage &image, const QRect &band,
                                        const QColor &background) {
        QColor ink = background;
        int strongest = -1;
        for (int y = band.top(); y <= band.bottom(); ++y) {
            for (int x = band.left(); x <= band.right(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                const int delta = distance(pixel, background);
                if (delta > strongest) {
                    strongest = delta;
                    ink = pixel;
                }
            }
        }
        return ink;
    };

    for (const WinUI3::ThemeMode theme : { WinUI3::ThemeMode::Light, WinUI3::ThemeMode::Dark }) {
        qobject_cast<WinUI3::Style *>(QApplication::style())->setThemeMode(theme);
        const WinUI3::Private::Tokens t = WinUI3::Private::tokens(handle->palette());
        QCOMPARE(t.splitterStroke, t.dark ? QColor(255, 255, 255, 21) : QColor(0, 0, 0, 15));
        QCOMPARE(t.splitterStrokeHover, t.dark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 41));
        QCOMPARE(t.strokeStrong.alpha(), t.dark ? 139 : 114);

        const QColor background = handle->palette().color(QPalette::Window);
        const auto renderGrip = [&](qreal hover) {
            setFrame(handle, "_winui_hover_progress", hover);
            setFrame(handle, "_winui_press_progress", 0.0);
            QImage image(40, 130, QImage::Format_ARGB32_Premultiplied);
            image.fill(background);
            QStyleOption option;
            option.initFrom(handle);
            option.rect = QRect(10, 15, 6, 100);
            option.state = QStyle::State_Enabled | QStyle::State_Horizontal;
            QPainter painter(&image);
            handle->style()->drawControl(QStyle::CE_Splitter, &option, &painter, handle);
            return image;
        };
        const QRect band(11, 20, 4, 90);
        const QColor restInk = darkestInk(renderGrip(0.0), band, background);
        const QColor hoverInk = darkestInk(renderGrip(1.0), band, background);

        setFrame(&bar, "_winui_hover_progress", 0.0);
        QStyleOptionSlider scroll;
        scroll.initFrom(&bar);
        scroll.orientation = bar.orientation();
        scroll.minimum = bar.minimum();
        scroll.maximum = bar.maximum();
        scroll.sliderPosition = bar.sliderPosition();
        scroll.sliderValue = bar.value();
        scroll.pageStep = bar.pageStep();
        scroll.upsideDown = false;
        const QRect thumb = bar.style()->subControlRect(QStyle::CC_ScrollBar, &scroll,
                                                        QStyle::SC_ScrollBarSlider, &bar);
        QCOMPARE(thumb.width(), 12);
        const QColor barInk = darkestInk(
                bar.grab().toImage(),
                QRect(thumb.left(), thumb.center().y() - 10, thumb.width(), 20), background);

        const QString themeName =
                theme == WinUI3::ThemeMode::Dark ? QStringLiteral("Dark") : QStringLiteral("Light");
        QVERIFY2(distance(restInk, barInk) > 24,
                 qPrintable(QStringLiteral("%1 rest splitter %2 vs thumb %3")
                                    .arg(themeName, restInk.name(), barInk.name())));
        QVERIFY2(distance(hoverInk, barInk) > 24,
                 qPrintable(QStringLiteral("%1 hover splitter %2 vs thumb %3")
                                    .arg(themeName, hoverInk.name(), barInk.name())));
        QVERIFY2(distance(hoverInk, t.accentFill) <= 12,
                 qPrintable(QStringLiteral("%1 hover splitter %2 vs accent token %3")
                                    .arg(themeName, hoverInk.name(), t.accentFill.name())));
        // Rest ink is the secondary stroke composited over the window:
        // visible enough to discover, still far from the thumb ink.
        QColor restComposite = WinUI3::Private::mix(background, t.splitterStrokeHover,
                                                    t.splitterStrokeHover.alphaF());
        restComposite.setAlpha(255);
        QVERIFY2(distance(restInk, restComposite) <= 12,
                 qPrintable(QStringLiteral("%1 rest splitter %2 vs stroke composite %3")
                                    .arg(themeName, restInk.name(), restComposite.name())));
        // Short capsule: outside the centered 36px fill the surface is bare.
        const QImage hoverImage = renderGrip(1.0);
        QCOMPARE(hoverImage.pixelColor(13, 20), background);
        QCOMPARE(hoverImage.pixelColor(13, 110), background);

        // Keyboard focus paints the focus ring on the handle.
        setFrame(handle, "_winui_focus_visible", true);
        QImage focusedImage(40, 130, QImage::Format_ARGB32_Premultiplied);
        focusedImage.fill(background);
        {
            QStyleOption option;
            option.initFrom(handle);
            option.rect = QRect(10, 15, 6, 100);
            option.state =
                    QStyle::State_Enabled | QStyle::State_Horizontal | QStyle::State_HasFocus;
            QPainter painter(&focusedImage);
            handle->style()->drawControl(QStyle::CE_Splitter, &option, &painter, handle);
        }
        QVERIFY2(distance(focusedImage.pixelColor(11, 65), t.focusOuter) <= 12,
                 qPrintable(QStringLiteral("%1 focused grip edge %2 vs focus outer %3")
                                    .arg(themeName, focusedImage.pixelColor(11, 65).name(),
                                         t.focusOuter.name())));
        setFrame(handle, "_winui_focus_visible", false);
    }
}

void WinUI3SplitterTest::dockResizeHandleHoverUsesAccent()
{
    // The dock resize grip shares CE_Splitter geometry but reaches accent
    // on hover (matching the toolbar grip), while CE_Splitter itself stays
    // on the secondary stroke (issue #272 contract above).
    QMainWindow host;
    auto *dock = new QDockWidget(QStringLiteral("Inspector"), &host);
    dock->setWidget(new QLabel(QStringLiteral("Dock content")));
    host.addDockWidget(Qt::RightDockWidgetArea, dock);
    host.resize(520, 260);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));

    const auto t = WinUI3::Private::tokens(dock->palette());
    const QColor background = dock->palette().color(QPalette::Window);
    const auto distance = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };
    const auto renderGrip = [&](QStyle::PrimitiveElement element, QStyle::State extra) {
        QImage image(40, 130, QImage::Format_ARGB32_Premultiplied);
        image.fill(background);
        QStyleOption option;
        option.initFrom(dock);
        option.rect = QRect(10, 15, 6, 100);
        option.state = QStyle::State_Enabled | extra;
        QPainter painter(&image);
        dock->style()->drawPrimitive(element, &option, &painter, dock);
        return image;
    };

    const QImage dockHover =
            renderGrip(QStyle::PE_IndicatorDockWidgetResizeHandle, QStyle::State_MouseOver);
    const QPoint center(13, 65);
    QColor accentComposite = WinUI3::Private::mix(background, t.accentFill, t.accentFill.alphaF());
    accentComposite.setAlpha(255);
    QVERIFY2(distance(dockHover.pixelColor(center), accentComposite) <= 12,
             qPrintable(QStringLiteral("dock hover grip %1 vs accent composite %2")
                                .arg(dockHover.pixelColor(center).name(), accentComposite.name())));
    // The dock fill is a short capsule (36px), not a long rail.
    QCOMPARE(dockHover.pixelColor(13, 20), background);
    QCOMPARE(dockHover.pixelColor(13, 110), background);

    const QImage dockRest = renderGrip(QStyle::PE_IndicatorDockWidgetResizeHandle, QStyle::State());
    QColor restComposite =
            WinUI3::Private::mix(background, t.splitterStrokeHover, t.splitterStrokeHover.alphaF());
    restComposite.setAlpha(255);
    QVERIFY2(distance(dockRest.pixelColor(center), restComposite) <= 12,
             qPrintable(QStringLiteral("dock rest grip %1 vs secondary stroke composite %2")
                                .arg(dockRest.pixelColor(center).name(), restComposite.name())));
}

QTEST_MAIN(WinUI3SplitterTest)
#include "tst_winui3splitters.moc"
