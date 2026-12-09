// SPDX-License-Identifier: LGPL-2.1-or-later
// QDial is a consistency extension derived from the radial gauge idiom of
// CommunityToolkit's RadialGauge (a Microsoft design-system control, not core
// WinUI). These contracts pin the shared angle geometry, the needle, the tick
// marks and the wrapping seam.
#include <winui3style/winui3style.h>

#include "winui3testhelpers.h"

#include <QDial>
#include <QImage>
#include <QPainter>
#include <QStyleOptionSlider>
#include <QtMath>
#include <QtTest>

class WinUI3DialTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void dialSubControlGeometry_data();
    void dialSubControlGeometry();
    void dialNeedleFollowsValue_data();
    void dialNeedleFollowsValue();
    void dialInvertedAppearanceMirrorsNeedle();
    void dialTicksFollowNotchesVisibility();
    void dialWrappingClosesTheGap();
    void dialDisabledUsesDisabledAccent();
};

void WinUI3DialTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3DialTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3DialTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

// Mirrors QDial::initStyleOption (qdial.cpp), which is protected.
static QStyleOptionSlider dialOption(const QDial &dial)
{
    QStyleOptionSlider option;
    option.initFrom(&dial);
    option.minimum = dial.minimum();
    option.maximum = dial.maximum();
    option.sliderPosition = dial.sliderPosition();
    option.sliderValue = dial.value();
    option.singleStep = dial.singleStep();
    option.pageStep = dial.pageStep();
    option.upsideDown = !dial.invertedAppearance();
    option.notchTarget = dial.notchTarget();
    option.dialWrapping = dial.wrapping();
    option.subControls = QStyle::SC_All;
    option.activeSubControls = QStyle::SC_None;
    if (!dial.notchesVisible()) {
        option.subControls &= ~QStyle::SC_DialTickmarks;
        option.tickPosition = QSlider::TicksAbove;
    } else {
        option.tickPosition = QSlider::NoTicks;
    }
    option.tickInterval = dial.notchSize();
    return option;
}

static QImage renderDial(QDial &dial, const QStyleOptionSlider &option)
{
    QImage image(dial.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(dial.palette().color(QPalette::Window));
    QPainter painter(&image);
    dial.style()->drawComplexControl(QStyle::CC_Dial, &option, &painter, &dial);
    return image;
}

static QPointF pointAtAngle(const QRect &rect, qreal angleDegrees, qreal radius)
{
    const qreal angle = qDegreesToRadians(angleDegrees);
    return QPointF(rect.center().x() + radius * qCos(angle),
                   rect.center().y() - radius * qSin(angle));
}

void WinUI3DialTest::dialSubControlGeometry_data()
{
    QTest::addColumn<int>("densityMode");
    QTest::newRow("standard") << int(WinUI3::DensityMode::Standard);
    QTest::newRow("compact") << int(WinUI3::DensityMode::Compact);
}

void WinUI3DialTest::dialSubControlGeometry()
{
    QFETCH(int, densityMode);
    qApp->style()->setProperty("densityMode", densityMode);
    QDial dial;
    dial.setRange(0, 100);
    dial.setValue(50);
    dial.resize(100, 100);
    const QStyleOptionSlider option = dialOption(dial);

    const QRect groove =
            dial.style()->subControlRect(QStyle::CC_Dial, &option, QStyle::SC_DialGroove, &dial);
    QVERIFY(!groove.isEmpty());
    // Same centered ring in both densities: QDial is not on the Compact
    // Sizing page, and the radial geometry is proportional to the widget.
    // The ring is inset by half the 6 px scale stroke plus a pixel, so the
    // stroked arc stays inside the widget instead of being clipped.
    QCOMPARE(groove.size(), QSize(92, 92));
    QCOMPARE(groove.center(), dial.rect().center());

    // Crop regression: no ink on the outermost row or column.
    const QImage image = renderDial(dial, option);
    const QColor background = dial.palette().color(QPalette::Window);
    for (int x = 0; x < image.width(); ++x) {
        QVERIFY2(colorDistance(image.pixelColor(x, 0), background) < 20,
                 "dial ink touches the top edge");
        QVERIFY2(colorDistance(image.pixelColor(x, image.height() - 1), background) < 20,
                 "dial ink touches the bottom edge");
    }
    for (int y = 0; y < image.height(); ++y) {
        QVERIFY2(colorDistance(image.pixelColor(0, y), background) < 20,
                 "dial ink touches the left edge");
        QVERIFY2(colorDistance(image.pixelColor(image.width() - 1, y), background) < 20,
                 "dial ink touches the right edge");
    }

    const QRect handle =
            dial.style()->subControlRect(QStyle::CC_Dial, &option, QStyle::SC_DialHandle, &dial);
    QVERIFY(handle.isValid());
    QVERIFY(groove.contains(handle));
    // The needle is the pinned 58% of the radius (RadialGauge NeedleLength).
    const QPointF tip = handle.center();
    const qreal length =
            std::hypot(tip.x() - dial.rect().center().x(), tip.y() - dial.rect().center().y());
    QVERIFY(qAbs(length - 0.58 * 50.0) <= 1.5);

    QCOMPARE(dial.style()->hitTestComplexControl(QStyle::CC_Dial, &option, handle.center(), &dial),
             QStyle::SC_DialHandle);
    const QPoint ringPoint(groove.left() + 2, groove.center().y());
    QCOMPARE(dial.style()->hitTestComplexControl(QStyle::CC_Dial, &option, ringPoint, &dial),
             QStyle::SC_DialGroove);
}

void WinUI3DialTest::dialNeedleFollowsValue_data()
{
    QTest::addColumn<int>("value");
    QTest::addColumn<qreal>("angle");
    // Non-wrapping sweep: minimum at 240 degrees, 300 degrees clockwise.
    QTest::newRow("minimum") << 0 << 240.0;
    QTest::newRow("middle") << 50 << 90.0;
    QTest::newRow("maximum") << 100 << -60.0;
}

void WinUI3DialTest::dialNeedleFollowsValue()
{
    QFETCH(int, value);
    QFETCH(qreal, angle);
    QDial dial;
    dial.setRange(0, 100);
    dial.setValue(value);
    dial.resize(100, 100);
    const QStyleOptionSlider option = dialOption(dial);

    const QRect handle =
            dial.style()->subControlRect(QStyle::CC_Dial, &option, QStyle::SC_DialHandle, &dial);
    const QPointF expected = pointAtAngle(dial.rect(), angle, 0.58 * 50.0);
    QVERIFY2(std::hypot(handle.center().x() - expected.x(), handle.center().y() - expected.y())
                     <= 1.5,
             "needle tip does not follow the pinned angle sweep");

    const QImage image = renderDial(dial, option);
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(dial.palette());
    const QPoint needle = pointAtAngle(dial.rect(), angle, 0.3 * 50.0).toPoint();
    QVERIFY2(colorDistance(image.pixelColor(needle), tokens.accentFill) < 40,
             "needle ink is missing at the value angle");
}

void WinUI3DialTest::dialInvertedAppearanceMirrorsNeedle()
{
    QDial dial;
    dial.setRange(0, 100);
    dial.setValue(0);
    dial.resize(100, 100);
    dial.setInvertedAppearance(true);
    const QStyleOptionSlider option = dialOption(dial);
    const QRect handle =
            dial.style()->subControlRect(QStyle::CC_Dial, &option, QStyle::SC_DialHandle, &dial);
    // QCommonStyle::calcArrow flips the position for inverted appearance:
    // value 0 points to the maximum end (bottom-right) instead of 240 degrees.
    QVERIFY(handle.center().x() > dial.rect().center().x());
    QVERIFY(handle.center().y() > dial.rect().center().y());
}

void WinUI3DialTest::dialTicksFollowNotchesVisibility()
{
    QDial dial;
    dial.setRange(0, 100);
    dial.setSingleStep(10);
    dial.setPageStep(10);
    dial.setNotchTarget(8.0);
    dial.resize(100, 100);
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(dial.palette());
    // The tick token is translucent: classify against its composite over the
    // dial background, never the raw colour.
    QImage composite(1, 1, QImage::Format_ARGB32_Premultiplied);
    composite.fill(dial.palette().color(QPalette::Window));
    {
        QPainter painter(&composite);
        painter.fillRect(composite.rect(), tokens.textTertiary);
    }
    const QColor tickInkColor = composite.pixelColor(0, 0);
    const auto tickInk = [&tickInkColor](const QImage &image) {
        int count = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (colorDistance(image.pixelColor(x, y), tickInkColor) < 40)
                    ++count;
        return count;
    };

    QImage image = renderDial(dial, dialOption(dial));
    QCOMPARE(tickInk(image), 0);
    dial.setNotchesVisible(true);
    image = renderDial(dial, dialOption(dial));
    QVERIFY(tickInk(image) > 0);
}

void WinUI3DialTest::dialWrappingClosesTheGap()
{
    QDial dial;
    dial.setRange(0, 100);
    dial.setValue(0);
    dial.resize(100, 100);
    const QColor background = dial.palette().color(QPalette::Window);
    // Sample just inside the outer ring at the 6 o'clock seam. The
    // non-wrapping dial leaves a gap there; a wrapping one draws the track.
    const QPoint seam(dial.rect().center().x(), dial.rect().bottom() - 2);

    QImage image = renderDial(dial, dialOption(dial));
    QVERIFY2(colorDistance(image.pixelColor(seam), background) < 12,
             "non-wrapping dial must leave the bottom seam empty");
    dial.setWrapping(true);
    image = renderDial(dial, dialOption(dial));
    QVERIFY2(colorDistance(image.pixelColor(seam), background) > 3,
             "wrapping dial must close the bottom seam");
}

void WinUI3DialTest::dialDisabledUsesDisabledAccent()
{
    QDial dial;
    dial.setRange(0, 100);
    dial.setValue(50);
    dial.resize(100, 100);
    dial.setEnabled(false);
    const QImage image = renderDial(dial, dialOption(dial));
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(dial.palette());
    const QColor needle = image.pixelColor(pointAtAngle(dial.rect(), 90.0, 30.0).toPoint());
    // The disabled accent is translucent: compare the composited pixel with
    // the composited token, never the raw colour.
    QImage composite(1, 1, QImage::Format_ARGB32_Premultiplied);
    composite.fill(dial.palette().color(QPalette::Window));
    {
        QPainter painter(&composite);
        painter.fillRect(composite.rect(), tokens.accentFillDisabled);
    }
    const QColor disabled = composite.pixelColor(0, 0);
    QVERIFY2(colorDistance(needle, disabled) < colorDistance(needle, tokens.accentFill),
             qPrintable(QStringLiteral("needle %1,%2,%3 vs disabled %4,%5,%6")
                                .arg(needle.red())
                                .arg(needle.green())
                                .arg(needle.blue())
                                .arg(disabled.red())
                                .arg(disabled.green())
                                .arg(disabled.blue())));
}

QTEST_MAIN(WinUI3DialTest)
#include "tst_winui3dial.moc"
