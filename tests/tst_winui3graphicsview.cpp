// SPDX-License-Identifier: LGPL-2.1-or-later
// QGraphicsView viewport-chrome contracts. Scene items are Qt-owned and not
// claimed; these tests cover only the mapped QAbstractScrollArea viewport and
// its mapped scrollbars.
#include <winui3style/winui3style.h>

#include "../src/lib/winui3helpers_p.h"
#include "../src/lib/winui3tokens_p.h"

#include <QApplication>
#include <QColor>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGroupBox>
#include <QImage>
#include <QPainter>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOption>
#include <QTest>
#include <QWidget>

#include "winui3testhelpers.h"

class WinUI3GraphicsViewTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void viewportInsideCardKeepsCardFillOverComposited();
    void bareViewportRevealsMaterialOverComposited();
};

void WinUI3GraphicsViewTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3GraphicsViewTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3GraphicsViewTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

namespace {
QGraphicsView *makeView(QWidget *parent, const QRect &geometry)
{
    auto *scene = new QGraphicsScene(parent);
    scene->setSceneRect(0, 0, 600, 900);
    scene->addRect(0, 0, 120, 90);
    auto *view = new QGraphicsView(scene, parent);
    view->setGeometry(geometry);
    return view;
}

void assertNoHoles(const QImage &frame, const QColor &fill)
{
    for (int y = 0; y < frame.height(); y += 4) {
        for (int x = 0; x < frame.width(); x += 4)
            QVERIFY2(frame.pixelColor(x, y) == fill,
                     qPrintable(QStringLiteral("card hole at %1,%2 actual=%3 expected=%4")
                                        .arg(x)
                                        .arg(y)
                                        .arg(frame.pixelColor(x, y).name())
                                        .arg(fill.name())));
    }
}

void assertHoles(const QImage &frame)
{
    int transparent = 0;
    for (int y = 0; y < frame.height(); y += 4) {
        for (int x = 0; x < frame.width(); x += 4)
            transparent += frame.pixelColor(x, y).alpha() == 0 ? 1 : 0;
    }
    QVERIFY2(transparent > 0, "bare viewport did not reveal the material");
}
} // namespace

void WinUI3GraphicsViewTest::viewportInsideCardKeepsCardFillOverComposited()
{
    // Mapped viewport chrome only: a QGraphicsView inside an opaque card keeps
    // the card's surface over a Composited material. QGraphicsScene items are
    // not painted by QStyle and are not claimed.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QWidget window;
    window.setProperty("_winui_backdrop", 1);
    window.setProperty("_winui_backdrop_effective", 2); // Composited
    QGroupBox card(QStringLiteral("Canvas"), &window);
    card.resize(300, 200);
    QGraphicsView *view = makeView(&card, QRect(20, 30, 240, 140));
    window.resize(360, 260);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QVERIFY(!card.property(WinUI3::Style::SurfaceProperty).isValid());
    QVERIFY(WinUI3::Private::paintsDirectlyOnBackdrop(view->viewport()));
    QVERIFY(WinUI3::Private::insideOpaqueCard(view->viewport()));
    QVERIFY(WinUI3::Private::isCardViewport(view->viewport()));
    QCOMPARE(static_cast<int>(window.property("_winui_backdrop_effective").toInt()), 2);
    QCOMPARE(view->verticalScrollBar()->width(),
             style->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, view));

    // isCardViewport() runs before the generic card-interior guard: the
    // viewport re-lays the card's veiled tone itself with Source composition.
    const QColor fill = WinUI3::Private::veiledCard(
            WinUI3::Private::tokens(view->viewport()->palette()).layer, true);
    QImage frame(view->viewport()->size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(fill);
    QStyleOption option;
    option.initFrom(view->viewport());
    option.rect = view->viewport()->rect();
    {
        QPainter painter(&frame);
        style->drawPrimitive(QStyle::PE_Widget, &option, &painter, view->viewport());
    }
    assertNoHoles(frame, fill);
    QCOMPARE(WinUI3::Private::tokens(view->palette()).dark,
             WinUI3::Private::tokens(card.palette()).dark);
}

void WinUI3GraphicsViewTest::bareViewportRevealsMaterialOverComposited()
{
    // A top-level QGraphicsView is a generic scroll chain: its viewport reveals
    // the material rather than painting a Window-role band. Scrollbars keep the
    // mapped 12 px extent; scene items remain Qt-owned.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QWidget window;
    window.setProperty("_winui_backdrop", 1);
    window.setProperty("_winui_backdrop_effective", 2); // Composited
    QGraphicsView *view = makeView(&window, QRect(20, 20, 240, 160));
    window.resize(300, 220);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QVERIFY(WinUI3::Private::paintsDirectlyOnBackdrop(view->viewport()));
    QCOMPARE(view->verticalScrollBar()->width(),
             style->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, view));
    QCOMPARE(static_cast<int>(window.property("_winui_backdrop_effective").toInt()), 2);

    QImage frame(view->viewport()->size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(Qt::white);
    QStyleOption option;
    option.initFrom(view->viewport());
    option.rect = view->viewport()->rect();
    {
        QPainter painter(&frame);
        style->drawPrimitive(QStyle::PE_Widget, &option, &painter, view->viewport());
    }
    assertHoles(frame);
    QCOMPARE(WinUI3::Private::tokens(view->palette()).dark,
             WinUI3::Private::tokens(window.palette()).dark);
}

QTEST_MAIN(WinUI3GraphicsViewTest)
#include "tst_winui3graphicsview.moc"
