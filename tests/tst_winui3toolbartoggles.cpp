// SPDX-License-Identifier: LGPL-2.1-or-later
// Checked toolbar-toggle contracts (issue #244): the checked surface maps
// the NavigationView selected-item ramp verbatim and the selection is
// carried by the rotated SelectionIndicator pill, compressed by the press
// progress exactly like the combo popup's selection marker. Split into its
// own binary per the 60 KB test-size ratchet; every pixelColor() assertion
// pairs with a QCOMPARE token assertion on the same state.
#include <winui3style/winui3style.h>

#include "../src/lib/winui3frameproperties_p.h"
#include "../src/lib/winui3helpers_p.h"
#include "../src/lib/winui3interactions_p.h"
#include "../src/lib/winui3qtcompat_p.h"
#include "../src/lib/winui3style_properties_p.h"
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
#include <QVariantAnimation>

class WinUI3ToolbarTogglesTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void toolbarToggleCheckedUsesQuietFillWithAccentPill_data();
    void toolbarToggleCheckedUsesQuietFillWithAccentPill();
    void toolbarToggleReselectUsesComboPopupDuration();
    void toolbarTogglePillHasThreeCrispRows();
    void toolbarTogglePressUsesComboPopupDuration();
    void toolbarToggleReleaseUsesComboPopupDuration();
    void toolbarToggleReleaseHonorsMotionEffectsOff();

private:
    QImage paintPanel(QToolButton *button, QStyle::State state, const QColor &surface) const;
    WinUI3::Style *style = nullptr;
};

void WinUI3ToolbarTogglesTest::initTestCase()
{
    style = new WinUI3::Style(WinUI3::ThemeMode::Light);
    qApp->setStyle(style);
}

void WinUI3ToolbarTogglesTest::cleanupTestCase()
{
    // A failed motion-off assertion must not leave the shared style muted for
    // other test functions in this binary.
    style->setProperty("motionEffects", true);
}

QImage WinUI3ToolbarTogglesTest::paintPanel(QToolButton *target, QStyle::State state,
                                            const QColor &surface) const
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
    // selection accent in every interaction state and compressed by the
    // press progress exactly like the combo popup's selection marker.
    QFETCH(int, themeMode);
    QVERIFY(style);
    style->setThemeMode(static_cast<WinUI3::ThemeMode>(themeMode));

    // A fresh toolbar per row: the frame registry and interaction state of a
    // shared toolbar would leak hover/press progress across themes.
    QToolBar toolbar;
    toolbar.setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar.setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("layer"));
    QAction *action = toolbar.addAction(QStringLiteral("Toggle"));
    action->setCheckable(true);
    action->setChecked(true);
    toolbar.show();
    (void)QTest::qWaitForWindowExposed(&toolbar);
    auto *button = qobject_cast<QToolButton *>(toolbar.widgetForAction(action));
    QVERIFY(button);

    const QColor surface = toolbar.palette().color(QPalette::Window);
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(toolbar.palette());
    const QSize size = button->size();
    const auto composite = [&surface](const QColor &overlay) {
        const qreal a = overlay.alphaF();
        return QColor(int(surface.red() * (1.0 - a) + overlay.red() * a),
                      int(surface.green() * (1.0 - a) + overlay.green() * a),
                      int(surface.blue() * (1.0 - a) + overlay.blue() * a));
    };

    const QPoint fillProbe(size.width() / 2, size.height() / 2);
    const QPoint pillProbe(size.width() / 2, size.height() - 3);

    const QImage resting = paintPanel(button, QStyle::State_Enabled | QStyle::State_On, surface);
    QVERIFY2(colorDistance(resting.pixelColor(fillProbe), composite(tokens.subtleHover)) <= 1,
             "a checked toolbar toggle must rest on the NavigationView selected fill");
    QCOMPARE(resting.pixelColor(pillProbe), tokens.selectionAccent);

    // The pill must be the selection carrier: an unchecked toolbar button
    // paints neither the quiet fill nor the pill.
    action->setChecked(false);
    const QImage unchecked = paintPanel(button, QStyle::State_Enabled, surface);
    QCOMPARE(unchecked.pixelColor(fillProbe), surface);
    QCOMPARE(unchecked.pixelColor(pillProbe), surface);
    action->setChecked(true);

    setFrame(button, "_winui_hover_progress", 1.0);
    const QImage hovered = paintPanel(
            button, QStyle::State_Enabled | QStyle::State_On | QStyle::State_MouseOver, surface);
    QVERIFY2(colorDistance(hovered.pixelColor(fillProbe), composite(tokens.subtlePressed)) <= 1,
             "a pointed checked toolbar toggle must use the selected hover fill");
    QCOMPARE(hovered.pixelColor(pillProbe), tokens.selectionAccent);

    setFrame(button, "_winui_press_progress", 1.0);
    const QImage pressed = paintPanel(button,
                                      QStyle::State_Enabled | QStyle::State_On
                                              | QStyle::State_Sunken | QStyle::State_MouseOver,
                                      surface);
    QVERIFY2(colorDistance(pressed.pixelColor(fillProbe), composite(tokens.subtleHover)) <= 1,
             "a pressed checked toolbar toggle must return to the selected rest surface");
    QCOMPARE(pressed.pixelColor(pillProbe), tokens.selectionAccent);
    // The pressed surface fill covers the whole button, so the compression
    // reads through the flank probe: inside the resting pill's long axis but
    // outside the 62.5% compressed one, rest shows the selection accent while
    // held shows the quiet pressed fill instead of the pill.
    // The 16 px marker leaves a 3 px flank between the resting and the
    // 62.5%-compressed half-length; probe that flank, not the rounded end.
    // Derive the row from the raster: the marker is now snapped to whole
    // device pixels, so its bottom row is one pixel higher than the old
    // device-centred placement.
    int pillRow = -1;
    for (int y = size.height() - 1; y >= 0; --y) {
        if (resting.pixelColor(QPoint(size.width() / 2, y)) == tokens.selectionAccent) {
            pillRow = y;
            break;
        }
    }
    QVERIFY(pillRow >= 0);
    int flankX = size.width() / 2;
    while (flankX + 1 < size.width()
           && resting.pixelColor(QPoint(flankX + 1, pillRow)) == tokens.selectionAccent)
        ++flankX;
    const QPoint pillFlankProbe(flankX, pillRow);
    QCOMPARE(resting.pixelColor(pillFlankProbe), tokens.selectionAccent);
    QVERIFY2(colorDistance(pressed.pixelColor(pillFlankProbe), composite(tokens.subtleHover)) <= 1,
             "a held pill must compress away from its resting flank");
}

void WinUI3ToolbarTogglesTest::toolbarToggleReselectUsesComboPopupDuration()
{
    QToolBar toolbar;
    QAction *action = toolbar.addAction(QStringLiteral("Toggle"));
    action->setCheckable(true);
    action->setChecked(true);
    toolbar.show();
    auto *button = qobject_cast<QToolButton *>(toolbar.widgetForAction(action));
    QVERIFY(button && button->isChecked());
    QCOMPARE(WinUI3::Private::interactionDuration(button, WinUI3::Private::InteractionMotion::Press,
                                                  true),
             167);

    // An unchecked toolbar toggle keeps the faster button duration.
    action->setChecked(false);
    QCOMPARE(WinUI3::Private::interactionDuration(button, WinUI3::Private::InteractionMotion::Press,
                                                  true),
             83);
}

void WinUI3ToolbarTogglesTest::toolbarTogglePillHasThreeCrispRows()
{
    QToolBar toolbar;
    QAction *action = toolbar.addAction(QStringLiteral("Toggle"));
    action->setCheckable(true);
    action->setChecked(true);
    toolbar.show();
    (void)QTest::qWaitForWindowExposed(&toolbar);
    auto *button = qobject_cast<QToolButton *>(toolbar.widgetForAction(action));
    QVERIFY(button);

    const QColor surface = toolbar.palette().color(QPalette::Window);
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(toolbar.palette());
    const QImage resting = paintPanel(button, QStyle::State_Enabled | QStyle::State_On, surface);
    const auto nearerAccent = [&](const QColor &c) {
        return colorDistance(c, tokens.selectionAccent) < colorDistance(c, surface);
    };

    // The popup marker is a 3 px capsule rasterized on whole device pixels:
    // three fully covered rows, a fully covered middle span on each, and a
    // soft 1.5 px cap at both long-axis ends. The old device-pixel-centred
    // placement smeared those three rows into four half-covered ones.
    const int cx = resting.width() / 2;
    int top = -1;
    for (int y = 0; y < resting.height(); ++y) {
        if (nearerAccent(resting.pixelColor(cx, y))) {
            top = y;
            break;
        }
    }
    QVERIFY(top >= 0);
    for (int row = top; row < top + 3; ++row)
        QCOMPARE(resting.pixelColor(cx, row), tokens.selectionAccent);
    QVERIFY(top == 0 || resting.pixelColor(cx, top - 1) != tokens.selectionAccent);
    QVERIFY(resting.pixelColor(cx, top + 3) != tokens.selectionAccent);
    if (top > 0)
        QVERIFY(!nearerAccent(resting.pixelColor(cx, top - 1)));
    QVERIFY(!nearerAccent(resting.pixelColor(cx, top + 3)));

    // The long-axis ends are drawn by the same AA roundedRect primitive as
    // the popup marker; their exact fractional coverage depends on the
    // platform rasterizer, so only the thin-axis row profile is asserted.
}

void WinUI3ToolbarTogglesTest::toolbarTogglePressUsesComboPopupDuration()
{
    QToolBar toolbar;
    QAction *action = toolbar.addAction(QStringLiteral("Toggle"));
    action->setCheckable(true);
    action->setChecked(true);
    toolbar.show();
    (void)QTest::qWaitForWindowExposed(&toolbar);
    auto *button = qobject_cast<QToolButton *>(toolbar.widgetForAction(action));
    QVERIFY(button);

    // The pressed compression of an already checked toggle is the same
    // 167 ms selection motion as reselecting a combo popup item - not the
    // synchronous pulse ordinary buttons use. Assert the real animation the
    // driver created, not the duration helper.
    QTest::qWait(200);
    QCOMPARE(style->findChildren<QVariantAnimation *>().size(), 0);
    QTest::mousePress(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    QTRY_VERIFY_WITH_TIMEOUT(!style->findChildren<QVariantAnimation *>().isEmpty(), 500);
    const auto animations = style->findChildren<QVariantAnimation *>();
    QCOMPARE(animations.size(), 1);
    QCOMPARE(animations.constFirst()->duration(), 167);
    QCOMPARE(animations.constFirst()->endValue().toReal(), 1.0);
    QTest::mouseRelease(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    QTest::qWait(250);

    // An unchecked button keeps the synchronous pulse: fast clicks stay
    // observable and no timer is allocated.
    action->setChecked(false);
    QTest::mousePress(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    QCOMPARE(style->findChildren<QVariantAnimation *>().size(), 0);
    QCOMPARE(WinUI3::Private::framePropertyRegistry().real(button, WinUI3::Private::pressProperty,
                                                           -1.0),
             1.0);
    QTest::mouseRelease(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
}

void WinUI3ToolbarTogglesTest::toolbarToggleReleaseUsesComboPopupDuration()
{
    QToolBar toolbar;
    QAction *action = toolbar.addAction(QStringLiteral("Toggle"));
    action->setCheckable(true);
    action->setChecked(true);
    toolbar.show();
    (void)QTest::qWaitForWindowExposed(&toolbar);
    auto *button = qobject_cast<QToolButton *>(toolbar.widgetForAction(action));
    QVERIFY(button);

    // The assertion is on the animation the driver actually created for the
    // release, not on the duration helper: QToolButton takes the
    // beginButtonPress/releaseButtonPress pulse path, which is the one that
    // drives the pill compression.
    QTest::qWait(200);
    QCOMPARE(style->findChildren<QVariantAnimation *>().size(), 0);
    QTest::mousePress(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    QTRY_VERIFY_WITH_TIMEOUT(!style->findChildren<QVariantAnimation *>().isEmpty(), 500);
    QCOMPARE(style->findChildren<QVariantAnimation *>().constFirst()->endValue().toReal(), 1.0);
    // Let the press ramp settle before the release so the two animations
    // cannot be confused in the registry.
    QTest::qWait(250);
    QTest::mouseRelease(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    // releaseButtonPress defers the animation by one event-loop tick; poll for
    // it instead of assuming a fixed delay on a loaded CI runner.
    QTRY_VERIFY_WITH_TIMEOUT(!style->findChildren<QVariantAnimation *>().isEmpty(), 500);
    const auto animations = style->findChildren<QVariantAnimation *>();
    QCOMPARE(animations.size(), 1);
    QCOMPARE(animations.constFirst()->duration(), 167);
    QCOMPARE(animations.constFirst()->endValue().toReal(), 0.0);
}

void WinUI3ToolbarTogglesTest::toolbarToggleReleaseHonorsMotionEffectsOff()
{
    QVERIFY(style->setProperty("motionEffects", false));
    QVERIFY(!WinUI3::Style::animationsAllowed());

    QToolBar toolbar;
    QAction *action = toolbar.addAction(QStringLiteral("Toggle"));
    action->setCheckable(true);
    action->setChecked(true);
    toolbar.show();
    (void)QTest::qWaitForWindowExposed(&toolbar);
    auto *button = qobject_cast<QToolButton *>(toolbar.widgetForAction(action));
    QVERIFY(button);

    QTest::mousePress(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    QCOMPARE(WinUI3::Private::framePropertyRegistry().real(button, WinUI3::Private::pressProperty,
                                                           -1.0),
             1.0);
    QTest::mouseRelease(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
    QTest::qWait(30);
    // No timed frame is created: the driver writes the settled press value
    // synchronously when animations are switched off.
    QCOMPARE(style->findChildren<QVariantAnimation *>().size(), 0);
    QCOMPARE(WinUI3::Private::framePropertyRegistry().real(button, WinUI3::Private::pressProperty,
                                                           -1.0),
             0.0);
    style->setProperty("motionEffects", true);
    QVERIFY(WinUI3::Style::animationsAllowed());
}

QTEST_MAIN(WinUI3ToolbarTogglesTest)
#include "tst_winui3toolbartoggles.moc"
