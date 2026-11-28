// SPDX-License-Identifier: LGPL-2.1-or-later
// Checked toolbar-toggle contracts (issue #244): the checked surface maps
// the NavigationView selected-item ramp verbatim and the selection is
// carried by the rotated SelectionIndicator pill. Split into its own binary
// per the 60 KB test-size ratchet; every pixelColor() assertion pairs with a
// QCOMPARE token assertion on the same state.
#include <winui3style/winui3style.h>

#include "../src/lib/winui3frameproperties_p.h"
#include "../src/lib/winui3helpers_p.h"
#include "../src/lib/winui3qtcompat_p.h"
#include "../src/lib/winui3tokens_p.h"
#include "winui3testhelpers.h"

#include <QAction>
#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QStyleOptionToolButton>
#include <QTest>
#include <QToolBar>
#include <QToolButton>

class WinUI3ToolbarTogglesTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void toolbarToggleCheckedUsesQuietFillWithAccentPill_data();
    void toolbarToggleCheckedUsesQuietFillWithAccentPill();

private:
    QImage paintPanel(QToolButton *button, QStyle::State state) const;
    QToolBar *toolbar = nullptr;
    QToolButton *button = nullptr;
    QColor surface;
    WinUI3::Private::Tokens tokens;
    WinUI3::Style *style = nullptr;
};

void WinUI3ToolbarTogglesTest::initTestCase()
{
    style = new WinUI3::Style(WinUI3::ThemeMode::Light);
    qApp->setStyle(style);
}

QImage WinUI3ToolbarTogglesTest::paintPanel(QToolButton *target, QStyle::State state) const
{
    QStyleOptionToolButton option;
    option.initFrom(target);
    option.rect = QRect(QPoint(), target->size());
    option.state = state | QStyle::State_AutoRaise;
    QImage image(target->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(surface);
    QPainter painter(&image);
    style->drawPrimitive(QStyle::PE_PanelButtonTool, &option, &painter, target);
    return image;
}

void WinUI3ToolbarTogglesTest::toolbarToggleCheckedUsesQuietFillWithAccentPill_data()
{
    QTest::addColumn<int>("themeMode");
    QTest::newRow("light") << int(WinUI3::ThemeMode::Light);
    QTest::newRow("dark") << int(WinUI3::ThemeMode::Dark);
}

void WinUI3ToolbarTogglesTest::toolbarToggleCheckedUsesQuietFillWithAccentPill()
{
    // Issue #244: a checked toolbar toggle maps the NavigationView
    // selected-item surface verbatim (SubtleFill at rest, its tertiary ramp
    // while pointed, back to SubtleFill while pressed) and carries the
    // selection with the rotated SelectionIndicator pill, painted in the
    // selection accent in every interaction state.
    QFETCH(int, themeMode);
    QVERIFY(style);
    style->setThemeMode(static_cast<WinUI3::ThemeMode>(themeMode));

    if (!toolbar) {
        toolbar = new QToolBar;
        toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        toolbar->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("layer"));
        QAction *action = toolbar->addAction(QStringLiteral("Toggle"));
        action->setCheckable(true);
        action->setChecked(true);
        toolbar->show();
        (void)QTest::qWaitForWindowExposed(toolbar);
        button = qobject_cast<QToolButton *>(toolbar->widgetForAction(action));
        QVERIFY(button);
    }
    // Re-resolve per row: setThemeMode() repolishes the toolbar, so the
    // surface colour and the token ramp differ between Light and Dark.
    surface = toolbar->palette().color(QPalette::Window);
    tokens = WinUI3::Private::tokens(toolbar->palette());

    const QSize size = button->size();
    const auto composite = [this](const QColor &overlay) {
        const qreal a = overlay.alphaF();
        return QColor(int(surface.red() * (1.0 - a) + overlay.red() * a),
                      int(surface.green() * (1.0 - a) + overlay.green() * a),
                      int(surface.blue() * (1.0 - a) + overlay.blue() * a));
    };

    const QPoint fillProbe(size.width() / 2, size.height() / 2);
    const QPoint pillProbe(size.width() / 2, size.height() - 3);

    const QImage resting = paintPanel(button, QStyle::State_Enabled | QStyle::State_On);
    QVERIFY2(colorDistance(resting.pixelColor(fillProbe), composite(tokens.subtleHover)) <= 1,
             "a checked toolbar toggle must rest on the NavigationView selected fill");
    QCOMPARE(resting.pixelColor(pillProbe), tokens.selectionAccent);

    // The pill must be the selection carrier: an unchecked toolbar button
    // paints neither the quiet fill nor the pill.
    QAction *action = toolbar->actions().constFirst();
    action->setChecked(false);
    const QImage unchecked = paintPanel(button, QStyle::State_Enabled);
    QCOMPARE(unchecked.pixelColor(fillProbe), surface);
    QCOMPARE(unchecked.pixelColor(pillProbe), surface);
    action->setChecked(true);

    setFrame(button, "_winui_hover_progress", 1.0);
    const QImage hovered =
            paintPanel(button, QStyle::State_Enabled | QStyle::State_On | QStyle::State_MouseOver);
    QVERIFY2(colorDistance(hovered.pixelColor(fillProbe), composite(tokens.subtlePressed)) <= 1,
             "a pointed checked toolbar toggle must use the selected hover fill");
    QCOMPARE(hovered.pixelColor(pillProbe), tokens.selectionAccent);

    setFrame(button, "_winui_press_progress", 1.0);
    const QImage pressed = paintPanel(button,
                                      QStyle::State_Enabled | QStyle::State_On
                                              | QStyle::State_Sunken | QStyle::State_MouseOver);
    QVERIFY2(colorDistance(pressed.pixelColor(fillProbe), composite(tokens.subtleHover)) <= 1,
             "a pressed checked toolbar toggle must return to the selected rest surface");
    QCOMPARE(pressed.pixelColor(pillProbe), tokens.selectionAccent);
    setFrame(button, "_winui_press_progress", 0.0);
    setFrame(button, "_winui_hover_progress", 0.0);
}

QTEST_MAIN(WinUI3ToolbarTogglesTest)
#include "tst_winui3toolbartoggles.moc"
