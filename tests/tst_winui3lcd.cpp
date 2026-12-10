// SPDX-License-Identifier: LGPL-2.1-or-later
// QLCDNumber draws its own segments from palette roles, so the style owns only
// its palette and its frame. These contracts pin that Fluent readout.
#include <winui3style/winui3style.h>

#include "winui3testhelpers.h"

#include <QImage>
#include <QLCDNumber>
#include <QPainter>
#include <QStyleOptionFrame>
#include <QtTest>

class WinUI3LcdTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void lcdReadoutPaletteFollowsTheme();
    void lcdFramePaintsControlOutline();
};

void WinUI3LcdTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3LcdTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3LcdTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

void WinUI3LcdTest::lcdReadoutPaletteFollowsTheme()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QWidget window;
    QLCDNumber lcd(4, &window);
    lcd.display(2026);
    // An application palette set before polish must come back on unpolish.
    QPalette custom = lcd.palette();
    const QColor customText(255, 0, 255);
    const QColor customLight(0, 255, 255);
    const QColor customDark(255, 255, 0);
    custom.setColor(QPalette::WindowText, customText);
    custom.setColor(QPalette::Light, customLight);
    custom.setColor(QPalette::Dark, customDark);
    lcd.setPalette(custom);

    window.resize(240, 96);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const auto checkReadout = [&lcd] {
        const WinUI3::Private::Tokens application = WinUI3::Private::tokens(qApp->palette());
        const QColor surface = lcd.palette().color(QPalette::Window);
        QCOMPARE(lcd.palette().color(QPalette::WindowText), application.textPrimary);
        // Both bevel tones fold into the inherited surface: flat readout.
        QCOMPARE(lcd.palette().color(QPalette::Light), surface);
        QCOMPARE(lcd.palette().color(QPalette::Dark), surface);
    };
    checkReadout();

    style->setThemeMode(WinUI3::ThemeMode::Dark);
    QCoreApplication::processEvents();
    checkReadout();
    style->setThemeMode(WinUI3::ThemeMode::Light);
    QCoreApplication::processEvents();
    checkReadout();

    // A palette installed after polish belongs to the application: the theme
    // refresh must disown the widget instead of clobbering it (this needs the
    // implicit snapshot installed when the style claimed the readout).
    const QColor runtimeText(255, 0, 0);
    const QColor runtimeLight(0, 255, 0);
    const QColor runtimeDark(0, 0, 255);
    QPalette runtime = lcd.palette();
    runtime.setColor(QPalette::WindowText, runtimeText);
    runtime.setColor(QPalette::Light, runtimeLight);
    runtime.setColor(QPalette::Dark, runtimeDark);
    lcd.setPalette(runtime);
    style->setThemeMode(WinUI3::ThemeMode::Dark);
    QCoreApplication::processEvents();
    QCOMPARE(lcd.palette().color(QPalette::WindowText), runtimeText);
    QCOMPARE(lcd.palette().color(QPalette::Light), runtimeLight);
    QCOMPARE(lcd.palette().color(QPalette::Dark), runtimeDark);

    style->unpolish(&lcd);
    QCOMPARE(lcd.palette().color(QPalette::WindowText), runtimeText);
    QCOMPARE(lcd.palette().color(QPalette::Light), runtimeLight);
    QCOMPARE(lcd.palette().color(QPalette::Dark), runtimeDark);
}

void WinUI3LcdTest::lcdFramePaintsControlOutline()
{
    QLCDNumber lcd(4);
    lcd.resize(120, 48);
    lcd.show();
    QVERIFY(QTest::qWaitForWindowExposed(&lcd));

    QStyleOptionFrame option;
    option.initFrom(&lcd);
    option.rect = lcd.rect();
    option.frameShape = QFrame::Box;
    option.lineWidth = 1;
    QImage image(lcd.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        lcd.style()->drawControl(QStyle::CE_ShapedFrame, &option, &painter, &lcd);
    }
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(lcd.palette());
    QCOMPARE(colorDistance(image.pixelColor(image.width() / 2, 0), tokens.stroke) < 8, true);
    QCOMPARE(colorDistance(image.pixelColor(0, image.height() / 2), tokens.stroke) < 8, true);
    // Rounded ControlRadius corners and a hollow interior: no 3D bevel.
    QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
    QCOMPARE(image.pixelColor(image.width() / 2, image.height() / 2).alpha(), 0);

    // NoFrame stays frameless instead of forcing the outline.
    option.frameShape = QFrame::NoFrame;
    QImage frameless(lcd.size(), QImage::Format_ARGB32_Premultiplied);
    frameless.fill(Qt::transparent);
    {
        QPainter painter(&frameless);
        lcd.style()->drawControl(QStyle::CE_ShapedFrame, &option, &painter, &lcd);
    }
    QCOMPARE(frameless.pixelColor(image.width() / 2, 0).alpha(), 0);
    QCOMPARE(frameless.pixelColor(0, image.height() / 2).alpha(), 0);
}

QTEST_MAIN(WinUI3LcdTest)
#include "tst_winui3lcd.moc"
