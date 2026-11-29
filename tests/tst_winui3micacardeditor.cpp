// SPDX-License-Identifier: LGPL-2.1-or-later
// Card-nested editor control samples over a live Mica backdrop. Split out of
// tst_winui3micacard.cpp because that binary is at the 60 KB ratchet (the
// Settings-page ComboBox regression, issue #72). Every grab()/pixelColor()
// assertion pairs with a QCOMPARE token/geometry assertion on the same state.
#include <winui3style/winui3backdrop.h>
#include <winui3style/winui3style.h>

#include "winui3testhelpers.h"

#include "../src/lib/winui3surfaces_p.h"
#include "../src/lib/winui3tokens_p.h"

#include <QComboBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionSpinBox>
#include <QTabWidget>

class WinUI3MicaCardEditorTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void comboBoxInsideCardKeepsCardFillOverComposited();
    void textBoxAndNumberBoxShareCardBackdropOverComposited();
};

void WinUI3MicaCardEditorTest::initTestCase()
{
    qApp->setStyle(new WinUI3::Style(WinUI3::ThemeMode::Light));
}

void WinUI3MicaCardEditorTest::init()
{
    if (auto *style = qobject_cast<WinUI3::Style *>(qApp->style())) {
        style->setThemeMode(WinUI3::ThemeMode::Light);
        style->setAccentColor({});
    }
}

void WinUI3MicaCardEditorTest::cleanup()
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

void WinUI3MicaCardEditorTest::comboBoxInsideCardKeepsCardFillOverComposited()
{
    // Settings-page ComboBox (issue #72): a QComboBox inside a SettingsCard /
    // group card must keep the card's veiled tone under a granted Composited
    // backdrop. Cards carry no SurfaceProperty, so paintsDirectlyOnBackdrop()
    // passes for the combo and its frame is Source-cleared — like the button
    // case in the mica-backdrop binary — but the combo used the bare erase
    // plus a parent-SurfaceProperty refill that never runs for a card. The
    // rounded control surface then left the corner cutouts at alpha 0 and the
    // live material showed through (the reported glitch). Dark/light x
    // Standard/Compact x group/SettingsCard x composited/NONE; every pixel
    // assert pairs with a token/geometry assertion on the same state.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    enum class CardKind { GroupBox, SettingsCard, TabPane, DocumentTabs };
    const auto checkComboOverCard = [&](bool dark, int density, CardKind kind, bool composited) {
        style->setThemeMode(dark ? WinUI3::ThemeMode::Dark : WinUI3::ThemeMode::Light);
        style->setProperty("densityMode", density);
        QWidget window;
        if (composited) {
            window.setProperty("_winui_backdrop", 1);
            window.setProperty("_winui_backdrop_effective", 2); // Composited
        }
        auto *island = new QWidget(&window);
        island->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("content"));
        island->setGeometry(0, 0, 480, 320);
        QWidget *card = kind == CardKind::GroupBox ? static_cast<QWidget *>(new QGroupBox(island))
                                                   : new WinUI3::SettingsCard(island);
        card->setGeometry(40, 40, 400, 240);
        QWidget *editorParent = card;
        const QWidget *fillOwner = card;
        if (kind == CardKind::TabPane || kind == CardKind::DocumentTabs) {
            auto *tabs = new QTabWidget(card);
            tabs->setDocumentMode(kind == CardKind::DocumentTabs);
            tabs->setGeometry(0, 0, card->width(), card->height());
            editorParent = new QWidget;
            tabs->addTab(editorParent, QStringLiteral("Preferences"));
            if (kind == CardKind::TabPane)
                fillOwner = tabs;
        }
        auto *combo = new QComboBox(editorParent);
        combo->addItems({ QStringLiteral("Automatic"), QStringLiteral("Notify me") });
        combo->setGeometry(60, 140, 160, 32);
        window.resize(480, 320);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        if (composited)
            WinUI3::Private::syncContentSurfacesForBackdrop(&window);
        // Token/geometry pairs for the pixel asserts below: the gate passes
        // only with a granted backdrop (a card carries no SurfaceProperty),
        // the card walk finds the ancestor either way, and the tone is the
        // veiled refill the owning card itself paints.
        QCOMPARE(WinUI3::Private::paintsDirectlyOnBackdrop(combo), composited);
        QVERIFY(WinUI3::Private::insideOpaqueCard(combo));
        // Group cards and tab panes paint Base. SettingsCards paint Button
        // even with document-mode tabs, since Qt skips the pane in that mode.
        const QPalette::ColorRole cardRole = kind == CardKind::GroupBox || kind == CardKind::TabPane
                ? QPalette::Base
                : QPalette::Button;
        const QColor cardTone = WinUI3::Private::veiledCard(
                fillOwner->palette().color(QPalette::Active, cardRole), composited);
        QCOMPARE(cardTone.alpha(),
                 composited ? qMin(fillOwner->palette().color(cardRole).alpha(),
                                   WinUI3::Private::VeiledCardAlpha)
                            : fillOwner->palette().color(cardRole).alpha());
        QCOMPARE(WinUI3::Private::cardRefillToneFor(combo, composited), cardTone);
        QCOMPARE(combo->geometry(), QRect(60, 140, 160, 32));
        // Mechanism: the real CC_ComboBox path over a seeded card canvas keeps
        // the card tone at the rounded corner the control surface never
        // reaches (RED over Mica: alpha 0 — the reported glitch; over NONE no
        // erase runs, so the seeded card tone stands), and the translucent
        // control fill composites ON the card tone once.
        QImage canvas(combo->size(), QImage::Format_ARGB32_Premultiplied);
        canvas.fill(cardTone);
        QStyleOptionComboBox option;
        option.initFrom(combo);
        option.rect = QRect(QPoint(), combo->size());
        option.state |= QStyle::State_Enabled;
        option.subControls = QStyle::SC_ComboBoxFrame | QStyle::SC_ComboBoxArrow;
        {
            QPainter painter(&canvas);
            style->drawComplexControl(QStyle::CC_ComboBox, &option, &painter, combo);
        }
        const QColor corner = canvas.pixelColor(0, 0);
        QCOMPARE(corner.alpha(), cardTone.alpha());
        QVERIFY(colorDistance(corner, cardTone) <= 4);
        QImage want(1, 1, QImage::Format_ARGB32_Premultiplied);
        want.fill(cardTone);
        {
            QPainter painter(&want);
            painter.fillRect(want.rect(), WinUI3::Private::tokens(combo->palette()).control);
        }
        const QColor expected = want.pixelColor(0, 0);
        const QColor center = canvas.pixelColor(canvas.rect().center());
        QCOMPARE(center.alpha(), expected.alpha());
        QVERIFY(colorDistance(center, expected) <= 4);
    };
    for (const bool dark : { false, true }) {
        for (const int density : { 0, 1 }) {
            for (const CardKind kind : { CardKind::GroupBox, CardKind::SettingsCard }) {
                checkComboOverCard(dark, density, kind, true);
                checkComboOverCard(dark, density, kind, false);
            }
            checkComboOverCard(dark, density, CardKind::TabPane, true);
            checkComboOverCard(dark, density, CardKind::DocumentTabs, true);
        }
    }
}

void WinUI3MicaCardEditorTest::textBoxAndNumberBoxShareCardBackdropOverComposited()
{
    // Issue #256. The pinned WinUI templates give TextBox and NumberBox the
    // identical TextControlBackground brush (ControlFillColorDefaultBrush);
    // over an opaque card on composited Mica both must composite over the
    // same rebuilt card tone. The old QLineEdit path only Source-cleared,
    // while CC_SpinBox rebuilt the card veil first, so siblings in one card
    // showed two different backdrops for one brush. Same recipe as the
    // ComboBox regression above.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QWidget window;
    window.setProperty("_winui_backdrop", 1);
    window.setProperty("_winui_backdrop_effective", 2);
    auto *island = new QWidget(&window);
    island->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("content"));
    island->setGeometry(0, 0, 480, 320);
    auto *card = new QGroupBox(QStringLiteral("Card"), island);
    card->setGeometry(40, 40, 400, 240);
    auto *focusSink = new QPushButton(QStringLiteral("Focus"), card);
    focusSink->setGeometry(20, 20, 80, 28);
    auto *line = new QLineEdit(card);
    line->setGeometry(20, 60, 220, 32);
    auto *spin = new QSpinBox(card);
    spin->setGeometry(20, 110, 220, 32);
    window.resize(480, 320);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    WinUI3::Private::syncContentSurfacesForBackdrop(&window);
    focusSink->setFocus();

    // Token/geometry pairs before the colour comparison: both editors see
    // the same TextControlBackground token and the same card tone.
    const WinUI3::Private::Tokens lineTokens = WinUI3::Private::tokens(line->palette());
    const WinUI3::Private::Tokens spinTokens = WinUI3::Private::tokens(spin->palette());
    QCOMPARE(lineTokens.control, spinTokens.control);
    const QColor cardTone =
            WinUI3::Private::veiledCard(WinUI3::Private::tokens(card->palette()).layer, true);
    QCOMPARE(cardTone.alpha(), card->palette().color(QPalette::Base).alpha());
    QCOMPARE(line->size(), spin->size());
    QVERIFY(WinUI3::Private::paintsDirectlyOnBackdrop(line));
    QVERIFY(WinUI3::Private::paintsDirectlyOnBackdrop(spin));
    QVERIFY(WinUI3::Private::insideOpaqueCard(line));
    QVERIFY(WinUI3::Private::insideOpaqueCard(spin));
    QVERIFY(!line->hasFocus());
    QVERIFY(!spin->hasFocus());

    const auto paint = [&](QWidget *target, bool complex, const QPoint &at) {
        QImage image(target->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(cardTone);
        QPainter painter(&image);
        if (complex) {
            QStyleOptionSpinBox option;
            option.initFrom(target);
            option.rect = QRect(QPoint(), target->size());
            option.state = QStyle::State_Enabled;
            option.frame = true;
            style->drawComplexControl(QStyle::CC_SpinBox, &option, &painter, target);
        } else {
            QStyleOptionFrame option;
            option.initFrom(target);
            option.rect = QRect(QPoint(), target->size());
            option.state = QStyle::State_Enabled;
            style->drawPrimitive(QStyle::PE_PanelLineEdit, &option, &painter, target);
        }
        painter.end();
        return image.pixelColor(at);
    };
    const QPoint center(line->width() / 2, line->height() / 2);
    const QColor lineFill = paint(line, false, center);
    const QColor spinFill = paint(spin, true, center);
    QCOMPARE(lineFill, spinFill);
    QVERIFY2(lineFill != cardTone, "the TextControlBackground fill is visible on both editors");
}

QTEST_MAIN(WinUI3MicaCardEditorTest)

#include "tst_winui3micacardeditor.moc"
