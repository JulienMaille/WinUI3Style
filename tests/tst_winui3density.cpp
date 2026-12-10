#include "winui3density_p.h"

#include <winui3style/winui3style.h>

#include <QApplication>
#include <QComboBox>
#include <QFontMetrics>
#include <QHeaderView>
#include <QLineEdit>
#include <QProxyStyle>
#include <QSpinBox>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionSpinBox>
#include <QTableView>
#include <QWidget>
#include <QtTest>

using WinUI3::Private::densityMetrics;
using WinUI3::Private::DensityMode;
using WinUI3::Private::densityModeFor;

class DensityReadProbe final : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int winuiDensity READ density)

public:
    int mode = 0;
    mutable int reads = 0;

    int density() const
    {
        ++reads;
        return mode;
    }
};

class WinUI3DensityTest final : public QObject
{
    Q_OBJECT

private slots:
    void profilesExposeDocumentedSizing();
    void localDensityInheritsAndOverrides();
    void styleDensityIsUsedAsFallback();
    void nullWidgetUsesApplicationStyleDensity();
    void nullWidgetSizingUsesReceiverStyleDensity_data();
    void nullWidgetSizingUsesReceiverStyleDensity();
    void onlyDensityDependentQueriesReadDensity_data();
    void onlyDensityDependentQueriesReadDensity();
    void layoutMetricsFollowFluentSpacing_data();
    void layoutMetricsFollowFluentSpacing();
};

void WinUI3DensityTest::profilesExposeDocumentedSizing()
{
    const auto &standard = densityMetrics(DensityMode::Standard);
    const auto &compact = densityMetrics(DensityMode::Compact);

    QCOMPARE(standard.textBoxHeight, 32);
    QCOMPARE(compact.textBoxHeight, 24);
    QCOMPARE(standard.comboBoxHeight, 32);
    QCOMPARE(compact.comboBoxHeight, 24);
    QCOMPARE(standard.menuBarItemHeight, 32);
    QCOMPARE(compact.menuBarItemHeight, 24);
    QCOMPARE(standard.listItemHeight, 40);
    QCOMPARE(compact.listItemHeight, 32);
    QCOMPARE(standard.treeItemHeight, 28);
    QCOMPARE(compact.treeItemHeight, 24);
    QCOMPARE(standard.navigationItemHeight, 40);
    QCOMPARE(compact.navigationItemHeight, 32);
    QCOMPARE(standard.comboPopupItemHeight, 40);
    QCOMPARE(compact.comboPopupItemHeight, 32);
    QCOMPARE(standard.menuItemHeight, compact.menuItemHeight);

    QCOMPARE(standard.tableItemHeight, 36);
    QCOMPARE(compact.tableItemHeight, 28);

    // Compact Sizing does not list these controls.  Their template slots are
    // consequently stable across the two profiles.
    QCOMPARE(standard.buttonHeight, compact.buttonHeight);
    QCOMPARE(standard.tabHeight, compact.tabHeight);
    QCOMPARE(standard.toggleTrackWidth, compact.toggleTrackWidth);
    QCOMPARE(standard.toggleTrackHeight, compact.toggleTrackHeight);
    QCOMPARE(standard.menuSeparatorHeight, compact.menuSeparatorHeight);
    QCOMPARE(standard.headerHeight, compact.headerHeight);
    QCOMPARE(standard.sliderGrooveMargin, compact.sliderGrooveMargin);
    QCOMPARE(standard.itemSelectionGutter, compact.itemSelectionGutter);
    QCOMPARE(standard.treeIndent, compact.treeIndent);
}

void WinUI3DensityTest::localDensityInheritsAndOverrides()
{
    QWidget root;
    QWidget child(&root);
    QWidget grandChild(&child);

    QCOMPARE(densityModeFor(&grandChild), DensityMode::Standard);

    root.setProperty("winuiDensity", QStringLiteral("compact"));
    QCOMPARE(densityModeFor(&grandChild), DensityMode::Compact);

    child.setProperty("winuiDensity", QStringLiteral("standard"));
    QCOMPARE(densityModeFor(&grandChild), DensityMode::Standard);

    grandChild.setProperty("winuiDensity", 1);
    QCOMPARE(densityModeFor(&grandChild), DensityMode::Compact);
}

void WinUI3DensityTest::styleDensityIsUsedAsFallback()
{
    QProxyStyle style;
    QWidget widget;
    widget.setProperty("densityMode", QStringLiteral("standard"));
    QCOMPARE(densityModeFor(&widget), DensityMode::Standard);

    // A style is a QObject, so the helper can consume a public Q_PROPERTY
    // without depending on the concrete Style class or its enum definition.
    widget.setStyle(&style);
    style.setProperty("densityMode", QStringLiteral("compact"));
    QCOMPARE(densityModeFor(&widget), DensityMode::Compact);
}

void WinUI3DensityTest::nullWidgetUsesApplicationStyleDensity()
{
    qApp->setStyle(new WinUI3::Style(WinUI3::DensityMode::Compact));
    QCOMPARE(densityModeFor(nullptr), DensityMode::Compact);
}

void WinUI3DensityTest::nullWidgetSizingUsesReceiverStyleDensity_data()
{
    QTest::addColumn<bool>("compactReceiver");
    QTest::addColumn<int>("fontPixelSize");
    QTest::newRow("compact-receiver-16px") << true << 16;
    QTest::newRow("compact-receiver-24px") << true << 24;
    QTest::newRow("standard-receiver-16px") << false << 16;
    QTest::newRow("standard-receiver-24px") << false << 24;
}

// A standalone receiver Style sizing with a null widget must resolve density
// from the receiver, not leak the application Style's density. The bound
// widget (widget->style() == receiver) is the pure-receiver reference; the
// null-widget hint must agree with it for every density profile.
void WinUI3DensityTest::nullWidgetSizingUsesReceiverStyleDensity()
{
    QFETCH(bool, compactReceiver);
    QFETCH(int, fontPixelSize);

    // Application style deliberately differs from the receiver.
    qApp->setStyle(new WinUI3::Style(compactReceiver ? WinUI3::DensityMode::Standard
                                                     : WinUI3::DensityMode::Compact));
    WinUI3::Style receiver(compactReceiver ? WinUI3::DensityMode::Compact
                                           : WinUI3::DensityMode::Standard);

    QFont font = qApp->font();
    font.setPixelSize(fontPixelSize);
    const QFontMetrics fm(font);

    QStyleOptionFrame lineOption;
    lineOption.fontMetrics = fm;
    QStyleOptionSpinBox spinOption;
    spinOption.fontMetrics = fm;
    QStyleOptionComboBox comboOption;
    comboOption.fontMetrics = fm;

    QSpinBox spin;
    spin.setStyle(&receiver);
    spin.setFont(font);
    QLineEdit line;
    line.setStyle(&receiver);
    line.setFont(font);
    QComboBox combo;
    combo.setStyle(&receiver);
    combo.setFont(font);

    const QSize content(60, fm.height());
    QCOMPARE(receiver.sizeFromContents(QStyle::CT_SpinBox, &spinOption, content, nullptr).height(),
             receiver.sizeFromContents(QStyle::CT_SpinBox, &spinOption, content, &spin).height());
    QCOMPARE(receiver.sizeFromContents(QStyle::CT_LineEdit, &lineOption, content, nullptr).height(),
             receiver.sizeFromContents(QStyle::CT_LineEdit, &lineOption, content, &line).height());
    QCOMPARE(
            receiver.sizeFromContents(QStyle::CT_ComboBox, &comboOption, content, nullptr).height(),
            receiver.sizeFromContents(QStyle::CT_ComboBox, &comboOption, content, &combo).height());
}

void WinUI3DensityTest::onlyDensityDependentQueriesReadDensity_data()
{
    QTest::addColumn<int>("mode");
    QTest::newRow("standard") << 0;
    QTest::newRow("compact") << 1;
}

void WinUI3DensityTest::onlyDensityDependentQueriesReadDensity()
{
    QFETCH(int, mode);
    WinUI3::Style style;
    DensityReadProbe parent;
    parent.mode = mode;
    QWidget child(&parent);
    QTableView table(&parent);
    QStyleOptionButton button;
    button.rect = QRect(0, 0, 100, 32);

    parent.reads = 0;
    QCOMPARE(style.pixelMetric(QStyle::PM_SmallIconSize, nullptr, &child), 16);
    QCOMPARE(style.subElementRect(QStyle::SE_PushButtonContents, &button, &child),
             QRect(8, 3, 84, 24));
    QCOMPARE(parent.reads, 0);

    QCOMPARE(style.pixelMetric(QStyle::PM_HeaderDefaultSectionSizeVertical, nullptr,
                               table.verticalHeader()),
             densityMetrics(mode == 1 ? DensityMode::Compact : DensityMode::Standard)
                     .tableItemHeight);
    QCOMPARE(parent.reads, 1);
}

void WinUI3DensityTest::layoutMetricsFollowFluentSpacing_data()
{
    // Fluent layout ramp: 8 epx between sibling controls, 12 epx between
    // content areas, 24 epx for the standard desktop window gutter. Compact
    // takes one ramp step down each (a judgment extension: Compact.xaml has
    // no layout gutters), staying on the 4 px grid.
    QTest::addColumn<int>("density");
    QTest::addColumn<int>("spacing");
    QTest::addColumn<int>("contentMargin");
    QTest::addColumn<int>("windowMargin");
    QTest::newRow("standard") << int(WinUI3::DensityMode::Standard) << 8 << 12 << 24;
    QTest::newRow("compact") << int(WinUI3::DensityMode::Compact) << 4 << 8 << 16;
}

void WinUI3DensityTest::layoutMetricsFollowFluentSpacing()
{
    QFETCH(int, density);
    QFETCH(int, spacing);
    QFETCH(int, contentMargin);
    QFETCH(int, windowMargin);
    WinUI3::Style style(WinUI3::ThemeMode::Light);
    QWidget window;
    window.setProperty("winuiDensity", density);
    QWidget child(&window);
    child.setProperty("winuiDensity", density);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutHorizontalSpacing, nullptr, &child), spacing);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutVerticalSpacing, nullptr, &child), spacing);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutLeftMargin, nullptr, &child), contentMargin);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutTopMargin, nullptr, &child), contentMargin);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutRightMargin, nullptr, &child), contentMargin);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutBottomMargin, nullptr, &child), contentMargin);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutLeftMargin, nullptr, &window), windowMargin);
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutTopMargin, nullptr, &window), windowMargin);
    // The option state still decides the window split when the widget is
    // given (QLayout queries its owner this way).
    QStyleOption option;
    option.state = QStyle::State_Window;
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutRightMargin, &option, &window), windowMargin);
    option.state = QStyle::State_None;
    QCOMPARE(style.pixelMetric(QStyle::PM_LayoutRightMargin, &option, &child), contentMargin);
}

QTEST_MAIN(WinUI3DensityTest)
#include "tst_winui3density.moc"
