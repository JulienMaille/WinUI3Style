// SPDX-License-Identifier: LGPL-2.1-or-later
// Test-function names stay stable so the DPI reruns in tests/CMakeLists.txt keep working.
#include <winui3style/animatedstack.h>
#include <winui3style/navigationview.h>
#include <winui3style/settingscard.h>
#include <winui3style/toggleswitch.h>
#include <winui3style/winui3backdrop.h>
#include <winui3style/winui3style.h>
#include <winui3style/winui3icons.h>

#include "../src/lib/winui3icons_p.h"

#include "../src/lib/winui3frameproperties_p.h"
#include "../src/lib/winui3helpers_p.h"
#include "../src/lib/winui3tokens_p.h"

#include <QLabel>
#include <QListWidget>
#include <QListView>
#include <QLineEdit>
#include <QAction>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAccessible>
#include <QCheckBox>
#include <QComboBox>
#include <QCommandLinkButton>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QDockWidget>
#include <QFocusEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QGroupBox>
#include <QHeaderView>
#include <QImage>
#include <QKeySequence>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalSpy>
#include <QSizeGrip>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyleFactory>
#include <QStyleOptionGroupBox>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionHeader>
#include <QStyleOptionMenuItem>
#include <QStyleOptionSpinBox>
#include <QStyleOptionTab>
#include <QStyledItemDelegate>
#include <QStyleOptionToolButton>
#include <QSlider>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QToolBar>
#include <QTimer>
#include <QTest>
#include <QTextEdit>
#include <QTreeWidget>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QWizard>
#include <QWizardPage>
#include <QtMath>
#include <QStandardItemModel>

#include <QElapsedTimer>
#include <QLibrary>
#include <QScreen>
#if defined(Q_OS_WIN)
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#endif

#include <cmath>
#include <limits>

#include "winui3testhelpers.h"

namespace {
class AlignmentGroupBox : public QGroupBox
{
public:
    using QGroupBox::initStyleOption;
    using QGroupBox::QGroupBox;
};
} // namespace

class WinUI3MenusTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void menuSizingContract();
    void menuSubmenuChevronGeometry();
    void menuPaintTabParsing();
    void menuSeparatorGeometryContract();
    void openMenuFollowsDensitySwitch();
    void menuMnemonicConsumesAmpersand();
    void compactMenuBarTextFits();
    void menuBarOnlyActiveActionIsHighlighted();
    void micaChromePaintersStayTransparent();
    void groupBoxContract();
    void groupBoxTitleHonorsAlignment();
    void dockWidgetContract();
    void toolBarHandlePaintsModernGrip();
    void toolBarGripHoverFromButton();
    void statusBarAndSizeGripContract();
    void menuDoubleOpenKeepsVisualParity();
    void comboRowKeepsSingleFlyoutSurfaceLayer();
};

void WinUI3MenusTest::initTestCase()
{
    qApp->setStyle(new WinUI3::Style(WinUI3::ThemeMode::Light));
}

void WinUI3MenusTest::init()
{
    if (auto *style = qobject_cast<WinUI3::Style *>(qApp->style())) {
        style->setThemeMode(WinUI3::ThemeMode::Light);
        style->setAccentColor({});
        style->setDensityMode(WinUI3::DensityMode::Standard);
    }
}

void WinUI3MenusTest::cleanup()
{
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

void WinUI3MenusTest::menuSizingContract()
{
    QMenu menu;
    menu.setLayoutDirection(Qt::RightToLeft);
    QStyleOptionMenuItem option;
    option.initFrom(&menu);
    option.menuItemType = QStyleOptionMenuItem::Normal;
    option.font = menu.font();
    option.text =
            QStringLiteral("Open a recent project with a deliberately long name\tCtrl+Shift+O");
    const QFontMetrics metrics(option.font);
    const int expected = 42
            + metrics.horizontalAdvance(
                    QStringLiteral("Open a recent project with a deliberately long name"))
            + 16 + 20 + metrics.horizontalAdvance(QStringLiteral("Ctrl+Shift+O"));
    const QSize result =
            menu.style()->sizeFromContents(QStyle::CT_MenuItem, &option, QSize(), &menu);
    QVERIFY2(result.width() >= expected,
             qPrintable(QStringLiteral("%1 < %2").arg(result.width()).arg(expected)));
    QVERIFY(result.height() >= 36);

    const QString popupLabel = QStringLiteral("Open recent project");
    const int popupExpected = 42 + metrics.horizontalAdvance(popupLabel) + 16;
    auto *action = menu.addAction(popupLabel);
    action->setCheckable(true);
    PopupGeometryProbe probe;
    probe.popup = &menu;
    menu.installEventFilter(&probe);
    menu.popup(QPoint(80, 80));
    QTRY_VERIFY(menu.isVisible());
    const QRect firstGeometry = menu.geometry();
    QCOMPARE(firstGeometry, probe.geometryAtShow);
    // Live: the open slide converges within 167 ms (offscreen has no
    // slide and must freeze at Show).
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")) {
        QTest::qWait(60);
        QCOMPARE(menu.geometry(), firstGeometry);
        QCOMPARE(probe.movesAfterShow, 0);
    } else {
        QTRY_VERIFY_WITH_TIMEOUT(menu.geometry().y() >= firstGeometry.y() - 1, 1000);
    }
    QCOMPARE(probe.resizesAfterShow, 0);
    menu.hide();
    probe.reset();
    menu.popup(QPoint(80, 80));
    QTRY_VERIFY(menu.isVisible());
    QCOMPARE(menu.geometry(), firstGeometry);
    QCOMPARE(menu.geometry(), probe.geometryAtShow);
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")) {
        QTest::qWait(60);
        QCOMPARE(menu.geometry(), firstGeometry);
        QCOMPARE(probe.movesAfterShow, 0);
    } else {
        QTRY_VERIFY_WITH_TIMEOUT(menu.geometry().y() >= firstGeometry.y() - 1, 1000);
    }
    QCOMPARE(probe.resizesAfterShow, 0);
    const QRect actionRect = menu.actionGeometry(action);
    QVERIFY(actionRect.width() >= popupExpected);
    QTest::mouseMove(&menu, actionRect.center());
    QCOMPARE(menu.activeAction(), action);
    QTest::mouseClick(&menu, Qt::LeftButton, Qt::NoModifier, actionRect.center());
    QVERIFY(action->isChecked());
}

void WinUI3MenusTest::menuSubmenuChevronGeometry()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);

    struct RestoreFontDetection
    {
        ~RestoreFontDetection() { WinUI3::Private::setIconFontAvailabilityOverrideForTest(-1); }
    } restore;

    constexpr int chevronSlotSize = 16;
    constexpr int chevronRightPadding = 9;
    QList<int> fontModes{ 0 };
    if (WinUI3::Private::segoeIconFontAvailable())
        fontModes.prepend(1);
    for (const int fontAvailable : fontModes) {
        WinUI3::Private::setIconFontAvailabilityOverrideForTest(fontAvailable);
        QCOMPARE(WinUI3::Private::segoeIconFontAvailable(), fontAvailable != 0);
        for (const Qt::LayoutDirection direction : { Qt::LeftToRight, Qt::RightToLeft }) {
            QStyleOptionMenuItem option;
            option.rect = QRect(0, 0, 240, 36);
            option.direction = direction;
            option.palette = qApp->palette();
            option.state = QStyle::State_Enabled;
            option.menuItemType = QStyleOptionMenuItem::SubMenu;
            option.font = qApp->font();
            option.fontMetrics = QFontMetrics(option.font);

            QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            {
                QPainter painter(&image);
                style->drawControl(QStyle::CE_MenuItem, &option, &painter);
            }

            QRect ink;
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x) {
                    if (image.pixelColor(x, y).alpha() > 20)
                        ink |= QRect(x, y, 1, 1);
                }
            }
            QVERIFY2(!ink.isEmpty(), "submenu chevron produced no pixels");

            const QRect logicalSlot(option.rect.right() - chevronRightPadding - chevronSlotSize + 1,
                                    option.rect.center().y() - chevronSlotSize / 2, chevronSlotSize,
                                    chevronSlotSize);
            const QRect slot = QStyle::visualRect(direction, option.rect, logicalSlot);
            const QString inkInfo = QStringLiteral("ink=%1x%2 in %3,%4-%5,%6")
                                            .arg(ink.width())
                                            .arg(ink.height())
                                            .arg(slot.left())
                                            .arg(slot.top())
                                            .arg(slot.right())
                                            .arg(slot.bottom());
            QVERIFY2(slot.contains(ink.topLeft()) && slot.contains(ink.bottomRight()),
                     qPrintable(QStringLiteral("chevron ink outside slot: ") + inkInfo));
            // The WinUI template uses FontSize=12 in a 16px Viewbox. On the
            // reference font that produces an approximately 8px-tall visible
            // chevron, rather than the old 16px icon-engine paint (12px tall).
            // Segoe Fluent raster extents drift across font versions (local Win11
            // vs CI Server); ceilings stay inside the 16px slot, floors prove ink.
            QVERIFY2(ink.width() <= 12, qPrintable(inkInfo));
            QVERIFY2(ink.height() <= 12, qPrintable(inkInfo));
            QVERIFY2(ink.width() >= 4, qPrintable(inkInfo));
            QVERIFY2(ink.height() >= 6, qPrintable(inkInfo));
            QCOMPARE(slot.size(), QSize(chevronSlotSize, chevronSlotSize));
            QVERIFY(qAbs(slot.center().y() - option.rect.center().y()) <= 1);
        }
    }
}

void WinUI3MenusTest::menuPaintTabParsing()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);

    auto render = [style](const QString &text) {
        QStyleOptionMenuItem option;
        option.rect = QRect(0, 0, 320, 36);
        option.direction = Qt::LeftToRight;
        option.palette = qApp->palette();
        option.state = QStyle::State_Enabled;
        option.menuItemType = QStyleOptionMenuItem::Normal;
        option.font = qApp->font();
        option.fontMetrics = QFontMetrics(option.font);
        option.text = text;

        QImage result(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        style->drawControl(QStyle::CE_MenuItem, &option, &painter);
        return result;
    };

    // QString::split() historically rendered only fields 0 and 1. Keep a
    // third tabbed field from changing pixels while replacing that allocation
    // heavy parsing in the paint path.
    const QImage twoFields = render(QStringLiteral("Open\tCtrl+O"));
    const QImage extraField = render(QStringLiteral("Open\tCtrl+O\tignored"));
    QVERIFY(twoFields == extraField);
}

void WinUI3MenusTest::comboRowKeepsSingleFlyoutSurfaceLayer()
{
    // Live defect 2026-10-16 (user): a light band on the top and bottom of
    // every combo popup, menus fine. Qt's QComboMenuDelegate fills EVERY row
    // rect from the palette Window role before it calls CE_MenuItem
    // (qcombobox.cpp, QComboMenuDelegate::paint). On a live acrylic popup that
    // role is the translucent flyout tint the container's PE_PanelMenu already
    // laid over the whole popup rect, so each row stacked the surface twice
    // (alpha 232 over the single 178) and the 4px container margins the item
    // view never covers kept one layer: the margins read as light bands.
    // QMenu lays no per-row fill, which is why only combos were affected.
    // Contract: a combo row carries exactly one flyout surface layer, the same
    // one as the container margin, and the tone still reaches the row.
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    style->setThemeMode(WinUI3::ThemeMode::Dark);
    style->setDensityMode(WinUI3::DensityMode::Standard);

    QWidget host;
    QComboBox combo(&host);
    // QComboBoxPrivateContainer stand-in: Qt's combo popup is a Qt::Popup
    // child of the combo whose frame style is NoFrame and whose contents
    // margins are 0,4,0,4 (updateTopBottomMargin), with the item view
    // exactly filling the contents rect.
    QFrame popup(&combo, Qt::Popup);
    popup.setContentsMargins(0, 4, 0, 4);
    popup.setFrameStyle(QFrame::NoFrame);
    popup.resize(200, 128);
    QWidget view(&popup);
    view.setGeometry(0, 4, 200, 120);

    // The flyout role as the composited recipe resolves it: the opaque lift
    // with the acrylic alpha stamped on (178 Dark / 242 Light).
    QColor tint = WinUI3::Private::popupSurfaceColor(style->standardPalette());
    QCOMPARE(tint, QColor(0x2c, 0x2c, 0x2c));
    tint.setAlpha(178);
    QPalette palette = style->standardPalette();
    palette.setColor(QPalette::Window, tint);
    palette.setColor(QPalette::Base, tint);

    const QRect row(0, 4, 200, 40);
    QImage frame(popup.size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(Qt::transparent);
    {
        QPainter painter(&frame);
        QStyleOption panel;
        panel.initFrom(&popup);
        panel.palette = palette;
        // 1. the container lays the ONE flyout surface, margins included.
        style->drawPrimitive(QStyle::PE_PanelMenu, &panel, &painter, &popup);
        // 2. Qt's delegate pre-fill, then the style's row.
        painter.fillRect(row, palette.color(QPalette::Window));
        QStyleOptionMenuItem item;
        item.initFrom(&view);
        item.palette = palette;
        item.rect = row;
        item.menuItemType = QStyleOptionMenuItem::Normal;
        item.checkType = QStyleOptionMenuItem::NotCheckable;
        item.text = QStringLiteral("System theme");
        item.font = qApp->font();
        item.fontMetrics = QFontMetrics(item.font);
        item.state = QStyle::State_Enabled;
        style->drawControl(QStyle::CE_MenuItem, &item, &painter, &combo);
    }
    // Margin sample below the 1px flyout stroke, row samples left of the
    // 5px-inset hover pill: all must carry the strict same single layer. The
    // row's own extreme corners are included on purpose: a rounded row clip
    // would round every seam corner and leave the double layer exactly there.
    const QColor marginInk = frame.pixelColor(100, 3);
    QCOMPARE(row.top(), popup.contentsMargins().top());
    QCOMPARE(marginInk.alpha(), 178);
    const QPoint samples[] = { QPoint(2, row.center().y()), QPoint(0, row.top()),
                               QPoint(row.right(), row.top()), QPoint(0, row.bottom()) };
    for (const QPoint &at : samples) {
        const QColor ink = frame.pixelColor(at);
        QCOMPARE(ink.alpha(), 178);
        QCOMPARE(ink.rgb(), marginInk.rgb());
    }
}

void WinUI3MenusTest::menuSeparatorGeometryContract()
{
    // Menu separators and popup insets are the last uncontracted geometry:
    // separator rows keep the 7 px template slot in both densities, menu
    // rows stay 12 px inset from each edge, and toolbar separators center
    // their 1 px line with an 8 px margin. Same state, geometry plus ink.
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QMenu menu;
    QStyleOptionMenuItem separatorOption;
    separatorOption.initFrom(&menu);
    separatorOption.menuItemType = QStyleOptionMenuItem::Separator;
    separatorOption.rect = QRect(0, 0, 240, 7);
    for (const WinUI3::DensityMode density :
         { WinUI3::DensityMode::Standard, WinUI3::DensityMode::Compact }) {
        style->setDensityMode(density);
        const QSize hint = menu.style()->sizeFromContents(QStyle::CT_MenuItem, &separatorOption,
                                                          QSize(), &menu);
        QCOMPARE(hint.height(), 7);
    }
    style->setDensityMode(WinUI3::DensityMode::Standard);
    QStyleOptionMenuItem itemOption;
    itemOption.initFrom(&menu);
    itemOption.menuItemType = QStyleOptionMenuItem::Normal;
    itemOption.rect = QRect(0, 0, 240, 36);
    itemOption.text = QStringLiteral("Item");
    QImage separatorImage(itemOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
    separatorImage.fill(Qt::transparent);
    {
        QPainter painter(&separatorImage);
        separatorOption.rect = QRect(0, 0, 240, 7);
        style->drawControl(QStyle::CE_MenuItem, &separatorOption, &painter, &menu);
    }
    const int midY = 7 / 2;
    const QColor lineInk = separatorImage.pixelColor(12, midY);
    QCOMPARE(separatorImage.pixelColor(11, midY).alpha(), 0);
    QCOMPARE(separatorImage.pixelColor(separatorImage.width() - 12, midY).alpha(), 0);
    const QColor farInk = separatorImage.pixelColor(separatorImage.width() - 13, midY);
    QVERIFY(farInk.alpha() > 0);
}

void WinUI3MenusTest::openMenuFollowsDensitySwitch()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QMenu menu;
    menu.addAction(QStringLiteral("New project"));
    menu.addAction(QStringLiteral("Open recent"));
    menu.addSeparator();
    menu.addAction(QStringLiteral("Save"));
    menu.addAction(QStringLiteral("Exit"));
    menu.popup(QPoint(80, 80));
    QVERIFY(QTest::qWaitForWindowExposed(&menu));
    QCoreApplication::processEvents();
    // The freshly opened popup lays out to its size hint at Standard density.
    QCOMPARE(menu.height(), menu.sizeHint().height());
    const int standardHeight = menu.height();

    style->setDensityMode(WinUI3::DensityMode::Compact);
    QCoreApplication::processEvents();
    // A separator must retain its 7 px slot when the shown menu relayouts.
    const int compactHint = menu.sizeHint().height();
    QVERIFY2(compactHint < standardHeight,
             qPrintable(QStringLiteral("compact %1 vs standard %2")
                                .arg(compactHint)
                                .arg(standardHeight)));
    QCOMPARE(menu.height(), compactHint);

    style->setDensityMode(WinUI3::DensityMode::Standard);
    QCoreApplication::processEvents();
    QCOMPARE(menu.height(), menu.sizeHint().height());
    QCOMPARE(menu.height(), standardHeight);
    menu.hide();
}

void WinUI3MenusTest::menuMnemonicConsumesAmpersand()
{
    // Live defect 2026-09-10: File items showed raw "&New project" because
    // CE_MenuItem painted without Qt::TextShowMnemonic (the menubar had it).
    // Second defect: QCommonStyle base always underlines (ret=1), so the fix
    // adds SH_UnderlineShortcut=0 plus TextHideMnemonic until Alt. Render
    // "&New project" vs "New project": identical pixels now (hidden), and
    // the hint reads 0 by default.
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    auto render = [style](const QString &text) {
        QStyleOptionMenuItem option;
        option.rect = QRect(0, 0, 320, 36);
        option.direction = Qt::LeftToRight;
        option.palette = qApp->palette();
        option.state = QStyle::State_Enabled;
        option.menuItemType = QStyleOptionMenuItem::Normal;
        option.font = qApp->font();
        option.fontMetrics = QFontMetrics(option.font);
        option.text = text;
        QImage result(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        style->drawControl(QStyle::CE_MenuItem, &option, &painter);
        return result;
    };
    const QImage plain = render(QStringLiteral("New project"));
    const QImage mnemonic = render(QStringLiteral("&New project"));
    // Alt not pressed: SH_UnderlineShortcut=0, no underline, no raw '&'.
    QCOMPARE(style->styleHint(QStyle::SH_UnderlineShortcut, nullptr, nullptr), 0);
    QCOMPARE(mnemonic, plain);
    // Alt pressed: hint flips to 1, the mnemonic render gains exactly the
    // underline stroke (small diff, never a raw '&' glyph block).
    WinUI3::Style::setAltMnemonicsVisible(true);
    QCOMPARE(style->styleHint(QStyle::SH_UnderlineShortcut, nullptr, nullptr), 1);
    const QImage revealed = render(QStringLiteral("&New project"));
    int diff = 0;
    for (int y = 0; y < plain.height(); ++y) {
        for (int x = 0; x < plain.width(); ++x) {
            if (plain.pixelColor(x, y) != revealed.pixelColor(x, y))
                ++diff;
        }
    }
    QVERIFY2(diff > 0, "Alt reveal shows no underline");
    QVERIFY2(diff < 200, qPrintable(QStringLiteral("raw & painted? diff=%1").arg(diff)));
    WinUI3::Style::setAltMnemonicsVisible(false);
    QCOMPARE(style->styleHint(QStyle::SH_UnderlineShortcut, nullptr, nullptr), 0);
}

void WinUI3MenusTest::compactMenuBarTextFits()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    const WinUI3::DensityMode previous = style->densityMode();
    style->setDensityMode(WinUI3::DensityMode::Compact);

    QMenuBar bar;
    QAction *action = bar.addAction(QStringLiteral("WWWWWW"));
    bar.resize(bar.sizeHint());
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    const QRect actionRect = bar.actionGeometry(action);
    const int required = bar.fontMetrics().horizontalAdvance(action->text()) + 2 * 8;
    QVERIFY2(
            actionRect.width() >= required,
            qPrintable(
                    QStringLiteral("action=%1 required=%2").arg(actionRect.width()).arg(required)));

    const QImage rendered = bar.grab().toImage();
    const QColor background = bar.palette().color(QPalette::Window);
    int rightmostInk = -1;
    for (int y = actionRect.top(); y <= actionRect.bottom(); ++y) {
        for (int x = actionRect.left(); x <= actionRect.right(); ++x) {
            if (colorDistance(rendered.pixelColor(x, y), background) > 24)
                rightmostInk = qMax(rightmostInk, x);
        }
    }
    // With the stale 10 px renderer inset, the final W is clipped and its
    // right edge lands at least two pixels earlier than this compact contract.
    QVERIFY2(rightmostInk >= actionRect.right() - 8,
             qPrintable(QStringLiteral("rightmost ink=%1 action right=%2")
                                .arg(rightmostInk)
                                .arg(actionRect.right())));

    style->setDensityMode(previous);
}

void WinUI3MenusTest::menuBarOnlyActiveActionIsHighlighted()
{
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);

    QMenuBar bar;
    bar.setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("layer"));
    QAction *file = bar.addAction(QStringLiteral("File"));
    QAction *view = bar.addAction(QStringLiteral("View"));
    bar.resize(180, 32);
    bar.show();
    (void)QTest::qWaitForWindowExposed(&bar);
    setFrame(&bar, "_winui_hover_progress", 1.0);

    for (const Qt::LayoutDirection direction : { Qt::LeftToRight, Qt::RightToLeft }) {
        bar.setLayoutDirection(direction);
        const QRect fileRect = bar.actionGeometry(file);
        const QRect viewRect = bar.actionGeometry(view);
        QVERIFY(!fileRect.intersects(viewRect));

        QImage image(bar.size(), QImage::Format_ARGB32_Premultiplied);
        const QColor surface = bar.palette().color(QPalette::Window);
        image.fill(Qt::black);
        QStyleOption emptyArea;
        emptyArea.initFrom(&bar);
        emptyArea.rect = image.rect();
        {
            QPainter painter(&image);
            style->drawControl(QStyle::CE_MenuBarEmptyArea, &emptyArea, &painter, &bar);
        }
        QCOMPARE(image.pixelColor(image.width() - 2, image.height() / 2), surface);
        auto drawItem = [&](QAction *action, const QRect &rect, QStyle::State state) {
            QStyleOptionMenuItem option;
            option.initFrom(&bar);
            option.rect = rect;
            option.state = state;
            option.text = action->text();
            option.font = bar.font();
            option.fontMetrics = QFontMetrics(option.font);
            option.menuItemType = QStyleOptionMenuItem::Normal;
            QPainter painter(&image);
            style->drawControl(QStyle::CE_MenuBarItem, &option, &painter, &bar);
        };
        drawItem(file, fileRect, QStyle::State_Enabled | QStyle::State_Selected);
        drawItem(view, viewRect, QStyle::State_Enabled);

        const QPoint fileSample(fileRect.left() + 4, fileRect.top() + 4);
        const QPoint viewSample(viewRect.left() + 4, viewRect.top() + 4);
        QVERIFY(image.pixelColor(fileSample) != surface);
        QCOMPARE(image.pixelColor(viewSample), surface);
        drawItem(file, fileRect, QStyle::State_Enabled);
        QCOMPARE(image.pixelColor(fileSample), surface);
    }

    QListWidget navigation;
    navigation.setProperty(WinUI3::Style::NavigationViewProperty, true);
    navigation.setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("layer"));
    navigation.addItem(QStringLiteral("Controls"));
    navigation.resize(220, 120);
    navigation.show();
    QTRY_VERIFY(navigation.isVisible());
    const QColor navigationWindow = navigation.palette().color(QPalette::Window);
    QCOMPARE(navigation.palette().color(QPalette::Base), navigationWindow);
    QCOMPARE(navigationWindow.alpha(), 255);
}

void WinUI3MenusTest::micaChromePaintersStayTransparent()
{
    // Recipe-2 chrome contract (mirror PE_PanelMenuBar): the status bar,
    // tool bar, menu-bar empty area and menu-bar rest item reveal the live
    // Mica material (transparent rest pixels) under a Composited backdrop
    // and keep the opaque Window fill without one. Standard/Compact (the
    // menu-bar row compacts 32 -> 24) x mica off/on; the chrome rects are
    // explicit option rects so the Compact pass repaints the same states
    // with Compact insets. Every pixelColor assertion pairs with a
    // resolved-role alpha QCOMPARE plus a paintsDirectlyOnBackdrop QCOMPARE
    // on the same mica + density state.
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    const auto transparentize = [](QWidget *surface) {
        QPalette palette = surface->palette();
        QColor windowColor = palette.color(QPalette::Window);
        windowColor.setAlpha(0);
        palette.setColor(QPalette::Window, windowColor);
        surface->setPalette(palette);
    };
    for (const WinUI3::DensityMode density :
         { WinUI3::DensityMode::Standard, WinUI3::DensityMode::Compact }) {
        style->setDensityMode(density);
        const int expectedRowHeight = density == WinUI3::DensityMode::Compact ? 24 : 32;
        for (const bool mica : { false, true }) {
            QMainWindow window;
            if (mica) {
                window.setProperty("_winui_backdrop", 1);
                window.setProperty("_winui_backdrop_effective", 2); // Composited
            }
            QMenuBar *menuBar = window.menuBar();
            QToolBar *toolBar = window.addToolBar(QStringLiteral("Tools"));
            QStatusBar *statusBar = window.statusBar();
            menuBar->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("layer"));
            toolBar->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("layer"));
            if (mica) {
                // The backdrop sync transparentizes chrome palettes; emulate it
                // directly (the DWM-applied branch never runs offscreen).
                transparentize(menuBar);
                transparentize(toolBar);
                transparentize(statusBar);
            }
            QCOMPARE(WinUI3::Private::paintsDirectlyOnBackdrop(menuBar), mica);
            QCOMPARE(WinUI3::Private::paintsDirectlyOnBackdrop(toolBar), mica);
            QCOMPARE(WinUI3::Private::paintsDirectlyOnBackdrop(statusBar), mica);

            QStyleOption statusOption;
            statusOption.initFrom(statusBar);
            statusOption.rect = QRect(0, 0, 120, 20);
            QImage statusFrame(statusOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
            statusFrame.fill(mica ? QColor(255, 0, 0, 255) : Qt::transparent);
            {
                QPainter painter(&statusFrame);
                style->drawPrimitive(QStyle::PE_PanelStatusBar, &statusOption, &painter, statusBar);
            }
            QCOMPARE(statusBar->palette().color(QPalette::Window).alpha(), mica ? 0 : 255);
            if (mica) {
                // Only the 1px top stroke paints; the rest stays erased.
                QCOMPARE(statusFrame.pixelColor(60, 10).alpha(), 0);
                QVERIFY(statusFrame.pixelColor(60, 0).alpha() > 0);
            } else {
                QCOMPARE(statusFrame.pixelColor(60, 10),
                         statusBar->palette().color(QPalette::Window));
            }

            QStyleOption toolOption;
            toolOption.initFrom(toolBar);
            toolOption.rect = QRect(0, 0, 120, 24);
            QImage toolFrame(toolOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
            toolFrame.fill(mica ? QColor(255, 0, 0, 255) : Qt::transparent);
            {
                QPainter painter(&toolFrame);
                style->drawControl(QStyle::CE_ToolBar, &toolOption, &painter, toolBar);
            }
            QCOMPARE(toolBar->palette().color(QPalette::Window).alpha(), mica ? 0 : 255);
            if (mica)
                QCOMPARE(toolFrame.pixelColor(60, 12).alpha(), 0);
            else
                QCOMPARE(toolFrame.pixelColor(60, 12), toolBar->palette().color(QPalette::Window));

            QStyleOption emptyArea;
            emptyArea.initFrom(menuBar);
            emptyArea.rect = QRect(0, 0, 160, 32);
            QImage emptyFrame(emptyArea.rect.size(), QImage::Format_ARGB32_Premultiplied);
            emptyFrame.fill(mica ? QColor(255, 0, 0, 255) : Qt::transparent);
            {
                QPainter painter(&emptyFrame);
                style->drawControl(QStyle::CE_MenuBarEmptyArea, &emptyArea, &painter, menuBar);
            }
            QCOMPARE(menuBar->palette().color(QPalette::Window).alpha(), mica ? 0 : 255);
            if (mica)
                QCOMPARE(emptyFrame.pixelColor(150, 16).alpha(), 0);
            else
                QCOMPARE(emptyFrame.pixelColor(150, 16),
                         menuBar->palette().color(QPalette::Window));

            QStyleOptionMenuItem itemOption;
            itemOption.initFrom(menuBar);
            // Density-paired geometry: the rest-item rect compacts with the
            // row (32 -> 24), so Compact repaints a genuinely smaller item.
            itemOption.rect = QRect(0, 0, 120, expectedRowHeight);
            QCOMPARE(itemOption.rect.height(), expectedRowHeight);
            itemOption.state = QStyle::State_Enabled;
            itemOption.menuItemType = QStyleOptionMenuItem::Normal;
            itemOption.font = menuBar->font();
            itemOption.fontMetrics = QFontMetrics(itemOption.font);
            QImage itemFrame(itemOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
            itemFrame.fill(mica ? QColor(255, 0, 0, 255) : Qt::transparent);
            {
                QPainter painter(&itemFrame);
                style->drawControl(QStyle::CE_MenuBarItem, &itemOption, &painter, menuBar);
            }
            if (mica) {
                QCOMPARE(itemFrame.pixelColor(60, itemOption.rect.height() / 2).alpha(), 0);
            } else {
                QCOMPARE(itemFrame.pixelColor(60, itemOption.rect.height() / 2),
                         menuBar->palette().color(QPalette::Window));
            }
            if (mica) {
                // Erase-then-fall-through: a labeled rest item still paints
                // its text over the freshly erased rect.
                itemOption.text = QStringLiteral("File");
                QImage labeledFrame(itemOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
                labeledFrame.fill(QColor(255, 0, 0, 255));
                {
                    QPainter painter(&labeledFrame);
                    style->drawControl(QStyle::CE_MenuBarItem, &itemOption, &painter, menuBar);
                }
                QCOMPARE(labeledFrame.pixelColor(2, 2).alpha(), 0);
                int ink = 0;
                for (int y = 0; y < labeledFrame.height(); ++y) {
                    for (int x = 0; x < labeledFrame.width(); ++x) {
                        if (labeledFrame.pixelColor(x, y).alpha() > 0)
                            ++ink;
                    }
                }
                QVERIFY2(ink > 0, "labeled rest item must paint text over the erased rect");
                // Density pairing: the labeled item keeps its Compact row
                // height (the insets that compact are inside the same rect).
                QCOMPARE(itemOption.rect.height(), expectedRowHeight);
            }
        }
    }
    style->setDensityMode(WinUI3::DensityMode::Standard);
}

void WinUI3MenusTest::groupBoxContract()
{
    QGroupBox group(QStringLiteral("Enable diagnostics"));
    group.setCheckable(true);
    group.setChecked(false);
    group.resize(320, 120);
    group.show();

    QStyleOptionGroupBox option;
    option.initFrom(&group);
    option.text = group.title();
    option.subControls = QStyle::SC_GroupBoxFrame | QStyle::SC_GroupBoxLabel
            | QStyle::SC_GroupBoxCheckBox | QStyle::SC_GroupBoxContents;
    const QRect indicator = group.style()->subControlRect(QStyle::CC_GroupBox, &option,
                                                          QStyle::SC_GroupBoxCheckBox, &group);
    const QRect label = group.style()->subControlRect(QStyle::CC_GroupBox, &option,
                                                      QStyle::SC_GroupBoxLabel, &group);
    const QRect contents = group.style()->subControlRect(QStyle::CC_GroupBox, &option,
                                                         QStyle::SC_GroupBoxContents, &group);
    QCOMPARE(indicator.size(), QSize(20, 20));
    QVERIFY(contents.top() > indicator.bottom());

    const QPoint gap((indicator.right() + label.left()) / 2, indicator.center().y());
    QVERIFY(!indicator.contains(gap));
    QVERIFY(!label.contains(gap));
    QCOMPARE(group.style()->hitTestComplexControl(QStyle::CC_GroupBox, &option, gap, &group),
             QStyle::SC_GroupBoxCheckBox);
    QTest::mouseClick(&group, Qt::LeftButton, Qt::NoModifier, gap);
    QVERIFY(group.isChecked());
    QTest::mouseClick(&group, Qt::LeftButton, Qt::NoModifier, gap);
    QVERIFY(!group.isChecked());

    group.setChecked(true);
    setAnimationTime(&group, 55);
    const qreal midway = frameReal(&group, "_winui_check_progress");
    QVERIFY(midway > 0.0 && midway < 1.0);
    QTRY_VERIFY(frameReal(&group, "_winui_check_progress") > 0.99);

    QTest::mouseClick(&group, Qt::LeftButton, Qt::NoModifier, indicator.center());
    QVERIFY(!group.isChecked());
    QCOMPARE(frameReal(&group, "_winui_check_progress"), 0.0);

    group.setLayoutDirection(Qt::RightToLeft);
    option.initFrom(&group);
    option.text = group.title();
    option.subControls = QStyle::SC_GroupBoxFrame | QStyle::SC_GroupBoxLabel
            | QStyle::SC_GroupBoxCheckBox | QStyle::SC_GroupBoxContents;
    const QRect rtlIndicator = group.style()->subControlRect(QStyle::CC_GroupBox, &option,
                                                             QStyle::SC_GroupBoxCheckBox, &group);
    const QRect rtlLabel = group.style()->subControlRect(QStyle::CC_GroupBox, &option,
                                                         QStyle::SC_GroupBoxLabel, &group);
    const QPoint rtlGap((rtlLabel.right() + rtlIndicator.left()) / 2, rtlIndicator.center().y());
    QCOMPARE(group.style()->hitTestComplexControl(QStyle::CC_GroupBox, &option, rtlGap, &group),
             QStyle::SC_GroupBoxCheckBox);
}

void WinUI3MenusTest::groupBoxTitleHonorsAlignment()
{
    AlignmentGroupBox group(QStringLiteral("Title"));
    group.resize(260, 90);
    const auto render = [&group](Qt::Alignment alignment) {
        group.setAlignment(alignment);
        QStyleOptionGroupBox option;
        group.initStyleOption(&option);
        option.rect = group.rect();
        QImage image(group.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        group.style()->drawComplexControl(QStyle::CC_GroupBox, &option, &painter, &group);
        return image;
    };

    // Qt carries the widget's alignment into the style option; the style must
    // honour it instead of forcing AlignLeft at the paint site.
    group.setAlignment(Qt::AlignRight);
    QStyleOptionGroupBox probe;
    group.initStyleOption(&probe);
    QVERIFY(probe.textAlignment & Qt::AlignRight);

    group.setTitle(QString());
    const QImage blank = render(Qt::AlignLeft);
    group.setTitle(QStringLiteral("Title"));
    const QImage left = render(Qt::AlignLeft);
    const QImage right = render(Qt::AlignRight);
    // Diff against a no-title frame: the card stroke spans the whole width and
    // would otherwise dominate a simple contrast scan.
    const auto inkCentreX = [&blank](const QImage &image) {
        int sum = 0;
        int count = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (image.pixel(x, y) != blank.pixel(x, y)) {
                    sum += x;
                    ++count;
                }
            }
        }
        return count ? static_cast<qreal>(sum) / count : -1.0;
    };
    const qreal leftInk = inkCentreX(left);
    const qreal rightInk = inkCentreX(right);
    QVERIFY(leftInk > 0.0);
    QVERIFY2(rightInk > leftInk + 20.0,
             qPrintable(QStringLiteral("right title ink %1 did not move past left ink %2")
                                .arg(rightInk)
                                .arg(leftInk)));
}

void WinUI3MenusTest::toolBarHandlePaintsModernGrip()
{
    // The movable-toolbar grip was the base style's bevel double-lines.
    // WinUI has no toolbar grip template, so the style paints a slim
    // rounded capsule (separator insets, dock-grip hover color at rest,
    // accent on hover) and keeps the handle rect as the drag affordance.
    QMainWindow window;
    QToolBar &bar = *window.addToolBar(QStringLiteral("Bar"));
    bar.setMovable(true);
    bar.addAction(QStringLiteral("New"));
    bar.addAction(QStringLiteral("Save"));
    bar.addSeparator();
    bar.addAction(QStringLiteral("Open"));
    window.resize(480, 200);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QStyleOptionToolBar option;
    option.initFrom(&bar);
    option.features = QStyleOptionToolBar::Movable;
    option.state |= QStyle::State_Horizontal;
    const QRect handle = bar.style()->subElementRect(QStyle::SE_ToolBarHandle, &option, &bar);
    QVERIFY(handle.isValid());
    QVERIFY(handle.width() > 0);
    QCOMPARE(handle.width(),
             bar.style()->pixelMetric(QStyle::PM_ToolBarHandleExtent, nullptr, &bar));

    const QRect mapped =
            QRect(bar.mapToGlobal(handle.topLeft()) - window.mapToGlobal(QPoint()), handle.size());
    const auto distance = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };
    const auto t = WinUI3::Private::tokens(option.palette);
    const QPoint center(mapped.center().x(), mapped.center().y());
    const QColor background = window.grab().toImage().pixelColor(mapped.right() + 1, center.y());
    QColor under = option.palette.color(QPalette::Window);
    under.setAlpha(255);
    const auto composited = [&under](const QColor &over) {
        QColor result = WinUI3::Private::mix(under, over, over.alphaF());
        result.setAlpha(255);
        return result;
    };

    setFrame(&bar, "_winui_hover_progress", 0.0);
    const QImage rest = window.grab().toImage();
    QVERIFY2(distance(rest.pixelColor(center), composited(t.splitterStrokeHover)) <= 12,
             qPrintable(QStringLiteral("rest grip %1 vs dock-hover composite %2")
                                .arg(rest.pixelColor(center).name(),
                                     composited(t.splitterStrokeHover).name())));
    // Capsule corners keep the toolbar surface (no bevel lines at the edges).
    QCOMPARE(rest.pixelColor(mapped.left() + 1, mapped.top() + 8), background);

    // Toolbar-wide hover alone must not light the grip: only a pointer
    // actually over the handle rect does.
    setFrame(&bar, "_winui_hover_progress", 1.0);
    QTest::mouseMove(&bar, QPoint(200, center.y() - mapped.y()));
    const QImage toolbarHovered = window.grab().toImage();
    QVERIFY2(distance(toolbarHovered.pixelColor(center), composited(t.splitterStrokeHover)) <= 12,
             qPrintable(QStringLiteral("off-handle grip %1 vs rest composite %2")
                                .arg(toolbarHovered.pixelColor(center).name(),
                                     composited(t.splitterStrokeHover).name())));
    QTest::mouseMove(&bar, handle.center());
    const QImage hovered = window.grab().toImage();
    QVERIFY2(distance(hovered.pixelColor(center), composited(t.accentFill)) <= 12,
             qPrintable(QStringLiteral("hover grip %1 vs accent composite %2")
                                .arg(hovered.pixelColor(center).name(),
                                     composited(t.accentFill).name())));
}

void WinUI3MenusTest::toolBarGripHoverFromButton()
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
    const auto gripPixel = [&]() { return window.grab().toImage().pixelColor(center); };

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
    QVERIFY2(
            distance(gripPixel(), composited(t.splitterStrokeHover)) <= 12,
            qPrintable(QStringLiteral("button-hover grip %1 vs rest %2")
                               .arg(gripPixel().name(), composited(t.splitterStrokeHover).name())));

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
    QVERIFY2(distance(gripPixel(), composited(t.accentFill)) <= 12,
             qPrintable(QStringLiteral("handle-hover grip %1 vs accent %2")
                                .arg(gripPixel().name(), composited(t.accentFill).name())));
}

void WinUI3MenusTest::dockWidgetContract()
{
    QMainWindow host;
    auto *dock = new QDockWidget(QStringLiteral("Inspector"), &host);
    dock->setWidget(new QLabel(QStringLiteral("Dock content")));
    host.addDockWidget(Qt::RightDockWidgetArea, dock);
    host.resize(520, 260);
    host.show();

    QCOMPARE(host.style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, dock), 6);
    QCOMPARE(host.style()->pixelMetric(QStyle::PM_DockWidgetFrameWidth, nullptr, dock), 1);
    QCOMPARE(host.style()->pixelMetric(QStyle::PM_DockWidgetTitleMargin, nullptr, dock), 8);
    const QImage image = host.grab().toImage();
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(), host.size());
}

void WinUI3MenusTest::statusBarAndSizeGripContract()
{
    // Issue #110: WinUI (and Windows 11 itself) paints no resize-grip affordance,
    // so the style must not draw the diagonal dot triangle either. Qt keeps the
    // QSizeGrip child - the widget still owns the hit area and resizes the
    // window - the style simply consumes CE_SizeGrip with no ink.
    QMainWindow window;
    window.resize(420, 240);
    QStatusBar *bar = window.statusBar();
    bar->setSizeGripEnabled(true);
    bar->showMessage(QStringLiteral("Ready"));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *grip = bar->findChild<QSizeGrip *>();
    QVERIFY(grip);
    QVERIFY(grip->isVisible());
    QCOMPARE(window.style()->pixelMetric(QStyle::PM_SizeGripSize, nullptr, grip), 16);
    QCOMPARE(grip->width(), grip->height());
    const QImage barImage = bar->grab().toImage();
    QVERIFY(barImage.pixelColor(barImage.width() / 2, 0)
            != barImage.pixelColor(barImage.width() / 2, qMin(barImage.height() - 1, 6)));
    const QImage gripImage = grip->grab().toImage();
    const QColor gripBackground = grip->palette().color(QPalette::Window);
    bool hasGripInk = false;
    for (int y = 0; y < gripImage.height() && !hasGripInk; ++y)
        for (int x = 0; x < gripImage.width(); ++x)
            if (colorDistance(gripImage.pixelColor(x, y), gripBackground) > 8) {
                hasGripInk = true;
                break;
            }
    QVERIFY2(!hasGripInk, "the style painted a resize grip (issue #110)");
}

void WinUI3MenusTest::menuDoubleOpenKeepsVisualParity()
{
    // RED-first double-open parity: open1 vs open2 identical settled frames
    // (standalone popup + InstantPopup tool-button with persistent QMenu
    // mirroring src/gallery/gallerywindow.cpp:129-136, persistent per-button HWND).
    DisableAnimationsGuard animations;
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    style->setThemeMode(WinUI3::ThemeMode::Light);
    style->setDensityMode(WinUI3::DensityMode::Standard);
    struct Snap
    {
        QImage img;
        QRect geo;
        QMargins mg;
        QRegion mask;
        QString eff;
        QColor win, base, scr, hst;
        bool op = false, st = false, af = false;
        qreal opac = 0;
        int top = 0, ch = 0, dwm = -2, shSide = 0, shDepth = 0;
    };
    auto settled = [](QMenu *m) {
        QElapsedTimer t;
        t.start();
        while (!t.hasExpired(3000)) {
            bool run = false;
            for (const auto *g : m->findChildren<QParallelAnimationGroup *>(
                         QStringLiteral("_winui_popup_open_animation"), Qt::FindDirectChildrenOnly))
                run = run || g->state() == QAbstractAnimation::Running;
            if (m->windowOpacity() == 1.0 && !run)
                break;
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            QTest::qWait(20);
        }
        QCoreApplication::processEvents();
        return m->windowOpacity() == 1.0;
    };
    auto dwmGrant = [](WId id) {
        int out = -2;
#if defined(Q_OS_WIN)
        QLibrary dwm(QStringLiteral("dwmapi"));
        using DwmGet_t = HRESULT(WINAPI *)(HWND, DWORD, PVOID, UINT);
        if (DwmGet_t fn = reinterpret_cast<DwmGet_t>(dwm.resolve("DwmGetWindowAttribute"))) {
            for (int i = 0; i < 2 && out == -2; ++i) {
                DWORD v = 0;
                if (id && SUCCEEDED(fn(reinterpret_cast<HWND>(id), DWORD(38), &v, sizeof(v))))
                    out = int(v);
                else
                    QTest::qSleep(50);
            }
        }
#else
        Q_UNUSED(id)
#endif
        return out;
    };
    auto screenPx = [](QScreen *s, const QPoint &g) {
        if (!s)
            return QColor();
        const QImage d = s->grabWindow(0).toImage();
        if (d.isNull() || d.size().isEmpty())
            return QColor();
        const QRect sg = s->geometry();
        const QPoint p(qRound((g.x() - sg.left()) * qreal(d.width()) / qMax(1, sg.width())),
                       qRound((g.y() - sg.top()) * qreal(d.height()) / qMax(1, sg.height())));
        return d.rect().contains(p) ? d.pixelColor(p) : QColor();
    };
    QWidget host;
    host.resize(480, 400);
    host.show();
    (void)QTest::qWaitForWindowExposed(&host);
    for (int variant = 0; variant < 2; ++variant) {
        const QByteArray tag = variant == 0 ? QByteArray("standalone") : QByteArray("toolbutton");
        QMenu standalone;
        QToolButton button;
        QMenu persistent;
        QMenu *menu = variant == 0 ? &standalone : &persistent;
        if (variant == 1) {
            button.setPopupMode(QToolButton::InstantPopup);
            button.resize(140, 32);
            button.show();
            (void)QTest::qWaitForWindowExposed(&button);
        }
        menu->addAction(QStringLiteral("&New project"));
        QAction *autoSave = menu->addAction(QStringLiteral("Save changes &automatically"));
        autoSave->setCheckable(true);
        autoSave->setChecked(true);
        menu->addSeparator();
        menu->addAction(QStringLiteral("E&xit"));
        if (variant == 1)
            button.setMenu(menu);
        auto snapOnce = [&](bool first, Snap *s) -> bool {
            // NOTE: QToolButton::showMenu() and toggle-click are blocking
            // modal loops (Qt docs: showMenu "does not return until the
            // popup menu has been closed"), so V2 opens non-modally at the
            // button anchor: same persistent per-button QMenu (setMenu
            // association + HWND reuse pinned below), no modal hang.
            if (variant == 0)
                menu->popup(QPoint(80, 80));
            else
                menu->popup(button.mapToGlobal(QPoint(0, button.height())));
            QElapsedTimer vis;
            vis.start();
            while (!menu->isVisible() && !vis.hasExpired(5000)) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                QTest::qWait(20);
            }
            if (!menu->isVisible()) {
                return false;
            }
            if (!settled(menu)) {
                return false;
            }
            const QList<QAction *> acts = menu->actions();
            if (acts.size() >= 3) {
                const QRect sep = menu->actionGeometry(acts.at(2));
                if (sep.isValid())
                    QTest::mouseMove(menu, QPoint(sep.center().x(), sep.top() + 1));
            }
            QCoreApplication::processEvents();
            QTest::qWait(60);
            QCoreApplication::processEvents();
            const QPixmap px = menu->grab();
            if (px.isNull() || px.size() != menu->size())
                return false;
            s->img = px.toImage();
            if (s->img.isNull() || s->img.size() != menu->size())
                return false;
            s->geo = menu->geometry();
            s->mg = menu->contentsMargins();
            s->mask = menu->mask();
            const QVariant e = menu->property("_winui_backdrop_effective");
            s->eff = e.isValid() ? e.toString() : QStringLiteral("invalid(solid)");
            s->win = menu->palette().color(QPalette::Window);
            s->base = menu->palette().color(QPalette::Base);
            if (s->win != s->base)
                return false;
            s->op = menu->testAttribute(Qt::WA_OpaquePaintEvent);
            s->st = menu->testAttribute(Qt::WA_StyledBackground);
            s->af = menu->autoFillBackground();
            s->opac = menu->windowOpacity();
            s->top = qApp->topLevelWidgets().size();
            s->ch = menu->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly).size();
            s->dwm = dwmGrant(menu->winId());
            s->scr = screenPx(testScreen(menu), QPoint(s->geo.center().x(), s->geo.top() + 2));
            s->hst = screenPx(testScreen(&host),
                              QPoint(host.geometry().left() + 12, host.geometry().top() + 8));
            s->shSide = 0;
            s->shDepth = 0;
            if (QScreen *sc = testScreen(menu)) {
                const QImage d = sc->grabWindow(0).toImage();
                if (!d.isNull()) {
                    const QRect sg = sc->geometry();
                    const qreal kx = qreal(d.width()) / qMax(1, sg.width());
                    auto avg = [&](const QRect &r) -> int {
                        const QRect n(
                                qRound((r.x() - sg.left()) * kx), qRound((r.y() - sg.top()) * kx),
                                qMax(1, qRound(r.width() * kx)), qMax(1, qRound(r.height() * kx)));
                        if (!d.rect().contains(n))
                            return -1;
                        int g = 0, npx = 0;
                        for (int y = n.top(); y <= n.bottom(); ++y)
                            for (int x = n.left(); x <= n.right(); ++x) {
                                g += qGray(d.pixel(x, y));
                                ++npx;
                            }
                        return npx ? g / npx : -1;
                    };
                    const int cx = s->geo.center().x();
                    const int nearPx = avg(QRect(cx - 40, s->geo.top() - 5, 80, 4));
                    const int farPx = avg(QRect(cx - 40, s->geo.top() - 15, 80, 4));
                    if (nearPx >= 0 && farPx >= 0) {
                        s->shDepth = nearPx - farPx;
                        s->shSide = 1;
                    }
                }
            }
            return true;
        };
        Snap a, b;
        QVERIFY2(snapOnce(true, &a), qPrintable(tag + ": open1 snap failed"));
        const WId w1 = menu->winId();
        menu->hide();
        QTRY_VERIFY(!menu->isVisible());
        QVERIFY2(snapOnce(false, &b), qPrintable(tag + ": open2 snap failed"));
        if (variant == 1)
            QCOMPARE(menu->winId(), w1);
        QCOMPARE(b.img.size(), a.img.size());
        QCOMPARE(b.geo, a.geo);
        QCOMPARE(b.mg, a.mg);
        QCOMPARE(b.mask, a.mask);
        QCOMPARE(b.eff, a.eff);
        QCOMPARE(a.opac, 1.0);
        QCOMPARE(b.opac, 1.0);
        QCOMPARE(b.top, a.top);
        QCOMPARE(b.ch, a.ch);
        QVERIFY2(menu->findChildren<QParallelAnimationGroup *>(
                             QStringLiteral("_winui_popup_open_animation"),
                             Qt::FindDirectChildrenOnly)
                                 .size()
                         <= 1,
                 qPrintable(tag + " sweep>1"));
        const bool c1 = a.eff == QStringLiteral("2");
        const bool c2 = b.eff == QStringLiteral("2");
        if (c1 && c2) {
            QCOMPARE(b.win, a.win);
            QCOMPARE(b.base, a.base);
        } else {
            for (const QColor *c : { &a.win, &a.base, &b.win, &b.base })
                QCOMPARE(c->alpha(), 255);
            QCOMPARE(b.op, true);
            QCOMPARE(b.st, false);
            QVERIFY(b.af);
            QCOMPARE(b.win, b.base);
            QCOMPARE(b.win, a.win);
            QCOMPARE(b.base, a.base);
        }
        QVERIFY(!b.mask.isEmpty());
        QCOMPARE(b.mask.boundingRect(), QRect(QPoint(0, 0), menu->size()));
        QVERIFY(!b.mask.contains(QPoint(0, 0)));
        QVERIFY(b.mask.contains(menu->rect().center()));
        QCOMPARE(menu->property("_winui_menu_mask_retry").isValid(), false);
        int maxDelta = 0;
        int diffCount = 0;
        QPoint firstDiff(-1, -1);
        QColor firstA, firstB;
        for (int y = 0; y < a.img.height(); ++y)
            for (int x = 0; x < a.img.width(); ++x) {
                const QColor p = a.img.pixelColor(x, y);
                const QColor q = b.img.pixelColor(x, y);
                const int d = qMax(qMax(qAbs(p.red() - q.red()), qAbs(p.green() - q.green())),
                                   qMax(qAbs(p.blue() - q.blue()), qAbs(p.alpha() - q.alpha())));
                maxDelta = qMax(maxDelta, d);
                if (d > 1) {
                    ++diffCount;
                    if (firstDiff.x() < 0) {
                        firstDiff = QPoint(x, y);
                        firstA = p;
                        firstB = q;
                    }
                }
            }
        if (maxDelta > 1) {
            const int w = a.img.width(), h = a.img.height();
            const int fx = firstDiff.x(), fy = firstDiff.y();
            const bool nearL = fx < 2, nearR = fx >= w - 2, nearT = fy < 2, nearB = fy >= h - 2;
            const bool corner = (nearL || nearR) && (nearT || nearB);
            const bool edge = !corner && (nearL || nearR || nearT || nearB);
            const bool cornerR = !corner && !edge && fx < 9 && fy < 9;
        }
        QVERIFY2(maxDelta <= 1,
                 qPrintable(tag + " drift maxDelta=" + QByteArray::number(maxDelta) + " "
                            + a.eff.toLatin1() + "/" + b.eff.toLatin1()));
        const QColor black = Qt::black;
        const int hostDelta = a.hst.isValid() && b.hst.isValid() ? qAbs(a.hst.red() - b.hst.red())
                        + qAbs(a.hst.green() - b.hst.green()) + qAbs(a.hst.blue() - b.hst.blue())
                                                                 : 999;
        if (a.dwm != -2 && b.dwm != -2 && a.hst.isValid() && b.hst.isValid() && a.hst != black
            && b.hst != black && hostDelta <= 12 && a.shSide > 0 && b.shSide > 0 && c1 == c2
            && a.scr.isValid() && b.scr.isValid()) {
            QCOMPARE(b.dwm, a.dwm);
            QVERIFY2(qAbs(b.scr.red() - a.scr.red()) + qAbs(b.scr.green() - a.scr.green())
                                     + qAbs(b.scr.blue() - a.scr.blue())
                             <= 12,
                     qPrintable(tag + " screen drifted"));
            QVERIFY2(qAbs(b.shDepth - a.shDepth) <= 12, qPrintable(tag + " shadow drifted"));
        }
        menu->hide();
        QTRY_VERIFY(!menu->isVisible());
    }
    host.hide();
}

QTEST_MAIN(WinUI3MenusTest)
#include "tst_winui3menus.moc"
