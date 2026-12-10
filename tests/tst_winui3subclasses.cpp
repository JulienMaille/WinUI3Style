// SPDX-License-Identifier: LGPL-2.1-or-later
// Audit of stock Qt subclasses of covered widgets. QFontComboBox is a
// QComboBox and QUndoView is a QListView, so every qobject_cast-based QStyle
// path must reach them unchanged and no base-style fallback may show through.
#include <winui3style/winui3style.h>

#include "winui3testhelpers.h"

#include <QFontComboBox>
#include <QImage>
#include <QPainter>
#include <QStyleOptionComboBox>
#include <QStyleOptionViewItem>
#include <QUndoCommand>
#include <QUndoStack>
#include <QUndoView>
#include <QtTest>

class WinUI3SubclassesTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void fontComboBoxUsesMappedComboSurface_data();
    void fontComboBoxUsesMappedComboSurface();
    void undoViewUsesMappedItemView_data();
    void undoViewUsesMappedItemView();
};

void WinUI3SubclassesTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3SubclassesTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3SubclassesTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

void WinUI3SubclassesTest::fontComboBoxUsesMappedComboSurface_data()
{
    QTest::addColumn<int>("densityMode");
    QTest::newRow("standard") << int(WinUI3::DensityMode::Standard);
    QTest::newRow("compact") << int(WinUI3::DensityMode::Compact);
}

void WinUI3SubclassesTest::fontComboBoxUsesMappedComboSurface()
{
    QFETCH(int, densityMode);
    qApp->style()->setProperty("densityMode", densityMode);
    const bool compact = densityMode == int(WinUI3::DensityMode::Compact);

    QFontComboBox fontCombo;
    fontCombo.resize(240, compact ? 24 : 32);
    fontCombo.show();
    QTRY_VERIFY(fontCombo.isVisible());

    QComboBox plainCombo;
    plainCombo.resize(fontCombo.size());
    plainCombo.addItem(fontCombo.currentFont().family());
    plainCombo.show();
    QTRY_VERIFY(plainCombo.isVisible());

    QStyleOptionComboBox option;
    option.initFrom(&fontCombo);
    option.rect = fontCombo.rect();
    option.direction = fontCombo.layoutDirection();
    option.editable = false;
    option.currentText = fontCombo.currentFont().family();
    option.subControls = QStyle::SC_All;
    option.state = QStyle::State_Enabled;

    // The subclass gets the mapped combo geometry, not QCommonStyle's.
    QCOMPARE(fontCombo.style()->pixelMetric(QStyle::PM_ComboBoxFrameWidth, &option, &fontCombo), 1);
    const QRect arrow = fontCombo.style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                          QStyle::SC_ComboBoxArrow, &fontCombo);
    QCOMPARE(arrow,
             plainCombo.style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                QStyle::SC_ComboBoxArrow, &plainCombo));

    // Same closed surface as a plain QComboBox for the same option.
    const auto render = [&option](QWidget *widget) {
        QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        widget->style()->drawComplexControl(QStyle::CC_ComboBox, &option, &painter, widget);
        return image;
    };
    QCOMPARE(render(&fontCombo), render(&plainCombo));

    // The popup container is the same mapped flyout. Its rows are not: Qt's
    // QFontFamilyDelegate is a plain QAbstractItemDelegate whose sizeHint()
    // and paint() never consult QStyle, so the ComboBoxItem row height and
    // our item paint cannot apply there (documented in docs/coverage.md).
    fontCombo.showPopup();
    QTRY_VERIFY(fontCombo.view()->isVisible());
    QWidget *popup = fontCombo.view()->window();
    QVERIFY(popup);
    QCOMPARE(popup->contentsMargins(), QMargins(0, 4, 0, 4));
    QVERIFY(fontCombo.view()->visualRect(fontCombo.model()->index(0, 0)).isValid());
    fontCombo.hidePopup();
}

void WinUI3SubclassesTest::undoViewUsesMappedItemView_data()
{
    QTest::addColumn<int>("densityMode");
    QTest::newRow("standard") << int(WinUI3::DensityMode::Standard);
    QTest::newRow("compact") << int(WinUI3::DensityMode::Compact);
}

void WinUI3SubclassesTest::undoViewUsesMappedItemView()
{
    QFETCH(int, densityMode);
    qApp->style()->setProperty("densityMode", densityMode);

    QUndoStack stack;
    stack.push(new QUndoCommand(QStringLiteral("First command")));
    stack.push(new QUndoCommand(QStringLiteral("Second command")));
    stack.push(new QUndoCommand(QStringLiteral("Third command")));

    QUndoView view(&stack);
    view.resize(320, 200);
    view.show();
    QTRY_VERIFY(view.isVisible());

    QAbstractItemModel *model = view.model();
    QVERIFY(model);
    QVERIFY(model->rowCount() >= 3);
    const QModelIndex first = model->index(0, 0);
    QVERIFY(first.isValid());
    const QRect rowRect = view.visualRect(first);
    QCOMPARE(rowRect.height(), densityMode == int(WinUI3::DensityMode::Compact) ? 32 : 40);

    // The selected row paints the shared accent marker at the leading edge,
    // so the view really goes through the mapped CE_ItemViewItem path.
    QStyleOptionViewItem option;
    option.initFrom(view.viewport());
    option.widget = view.viewport();
    option.rect = rowRect;
    option.index = first;
    option.text = first.data().toString();
    option.features = QStyleOptionViewItem::HasDisplay;
    option.state = QStyle::State_Enabled | QStyle::State_Selected;
    QImage image(view.viewport()->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(view.viewport()->palette().color(QPalette::Base));
    {
        QPainter painter(&image);
        view.style()->drawControl(QStyle::CE_ItemViewItem, &option, &painter, view.viewport());
    }
    const WinUI3::Private::Tokens tokens = WinUI3::Private::tokens(view.viewport()->palette());
    const int markerY = rowRect.center().y();
    bool marker = false;
    for (int x = 0; x < 8 && !marker; ++x)
        marker = colorDistance(image.pixelColor(x, markerY), tokens.selectionAccent) < 18;
    QVERIFY2(marker, "no accent selection marker on the QUndoView row");
}

QTEST_MAIN(WinUI3SubclassesTest)
#include "tst_winui3subclasses.moc"
