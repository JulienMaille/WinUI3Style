#include <winui3style/winui3style.h>
#include <winui3style/navigationview.h>

#include "../src/lib/winui3tokens_p.h"

#include <QAbstractListModel>
#include <QApplication>
#include <QCoreApplication>
#include <QMetaProperty>
#include <QComboBox>
#include <QIcon>
#include <QImage>
#include <QDateEdit>
#include <QHeaderView>
#include <QPointer>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QSignalSpy>
#include <QStyleOption>
#include <QStyleOptionComboBox>
#include <QStyleFactory>
#include <QTableView>
#include <QTabBar>
#include <QTest>
#include <QToolButton>
#include <QToolTip>
#include <QStyleOptionToolButton>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>

class DensityApiLayoutProbe final : public QWidget
{
public:
    using QWidget::QWidget;
    int layoutRequests = 0;

protected:
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::LayoutRequest)
            ++layoutRequests;
        return QWidget::event(event);
    }
};

class DeletingDensityHeader final : public QHeaderView
{
public:
    using QHeaderView::QHeaderView;
    QPointer<QWidget> victim;
    bool armed = false;

protected:
    bool event(QEvent *event) override
    {
        if (armed && event->type() == QEvent::StyleChange && victim)
            delete victim.data();
        return QHeaderView::event(event);
    }
};

class CountingComboModel final : public QStandardItemModel
{
public:
    mutable int reads = 0;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override
    {
        ++reads;
        return QStandardItemModel::data(index, role);
    }
};

class CountingListModel final : public QAbstractListModel
{
public:
    explicit CountingListModel(int rows) : m_rows(rows) { }
    mutable int reads = 0;
    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : m_rows;
    }
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override
    {
        ++reads;
        if (role == Qt::DisplayRole)
            return index.row() == 0 && !m_long.isEmpty() ? m_long : QStringLiteral("Item");
        return {};
    }
    void setLongText(const QString &text)
    {
        m_long = text;
        emit dataChanged(index(0, 0), index(0, 0));
    }
    void appendRow()
    {
        beginInsertRows({}, m_rows, m_rows);
        ++m_rows;
        endInsertRows();
    }

private:
    int m_rows;
    QString m_long;
};

class WinUI3DensityApiTest final : public QObject
{
    Q_OBJECT

private slots:
    void publicPropertyAndConstructors();
    void inheritedLocalProperty();
    void runtimeInvalidatesLayout();
    void densityChangeSurvivesChildDeletion();
    void geometryContractsAndInvariants();
    void splitButtonMenuWidthMatchesPinnedTemplate();
    void verticalSizeHints_data();
    void verticalSizeHints();
    void navigationViewRelayoutsAtRuntime();
    void comboClosedTextContracts();
    void comboMetricsCacheTracksModelChanges();
    void comboMetricsCacheHandlesMiddleEditsAndCap();
    void comboMetricsCacheSurvivesComboDestroyedDuringInsert();
    void spinBoxPrefixSuffixSizingContract();
    void nullOptionGeometryContracts();
    void nullWidgetComplexPaintContracts();
    void pluginAliases();
    void applicationTooltipPaletteRestoration();
    void applicationTooltipFontRestoration();
    void applicationFontOverrideSurvivesUnpolish();
    void applicationPaletteOverrideSurvivesThemeAndUnpolish();
    void largeFontControlSizing_data();
    void largeFontControlSizing();
};

void WinUI3DensityApiTest::comboMetricsCacheTracksModelChanges()
{
    WinUI3::Style style;
    CountingComboModel model;
    for (int i = 0; i < 1000; ++i)
        model.appendRow(new QStandardItem(QStringLiteral("Item")));
    QComboBox combo;
    combo.setModel(&model);
    combo.setStyle(&style);
    QStyleOptionComboBox option;
    option.initFrom(&combo);
    const auto measure = [&] {
        return style.sizeFromContents(QStyle::CT_ComboBox, &option, QSize(100, 25), &combo);
    };
    const QSize initial = measure();
    model.reads = 0;
    QCOMPARE(measure(), initial);
    QVERIFY2(model.reads < 20, "cached measurement still scanned the model");
    model.reads = 0;
    model.setData(model.index(0, 0), QString(100, QLatin1Char('W')));
    QVERIFY(measure().width() > initial.width());
    QVERIFY2(model.reads < 20, "editing one row rescanned the model");
    model.reads = 0;
    model.setData(model.index(0, 0), QStringLiteral("Item"));
    QCOMPARE(measure(), initial);
    QVERIFY2(model.reads < 20, "editing one row back rescanned the model");
    model.removeRow(0);
    QCOMPARE(measure(), initial);
    model.reads = 0;
    model.appendRow(new QStandardItem(QString(80, QLatin1Char('M'))));
    QVERIFY(measure().width() > initial.width());
    QVERIFY2(model.reads < 20, "appending a row rescanned the model");
    model.clear();
    model.appendRow(new QStandardItem(QStringLiteral("Item")));
    QCOMPARE(measure(), initial);
    CountingComboModel replacement;
    replacement.appendRow(new QStandardItem(QString(90, QLatin1Char('W'))));
    combo.setModel(&replacement);
    QVERIFY(measure().width() > initial.width());
    combo.setModel(&model);
    QCOMPARE(measure(), initial);
    auto *parent = new QStandardItem(QStringLiteral("Parent"));
    parent->appendRow(new QStandardItem(QString(70, QLatin1Char('W'))));
    model.appendRow(parent);
    combo.setRootModelIndex(parent->index());
    QVERIFY(measure().width() > initial.width());
    combo.setRootModelIndex({});
    QCOMPARE(measure(), initial);
}

void WinUI3DensityApiTest::comboMetricsCacheHandlesMiddleEditsAndCap()
{
    WinUI3::Style style;
    CountingComboModel model;
    for (int i = 0; i < 1000; ++i)
        model.appendRow(new QStandardItem(QStringLiteral("Item")));
    QComboBox combo;
    combo.setModel(&model);
    combo.setStyle(&style);
    QStyleOptionComboBox option;
    option.initFrom(&combo);
    const auto measure = [&] {
        return style.sizeFromContents(QStyle::CT_ComboBox, &option, QSize(100, 25), &combo);
    };
    const QSize initial = measure();
    model.insertRow(500, new QStandardItem(QString(120, QLatin1Char('W'))));
    model.reads = 0;
    QVERIFY(measure().width() > initial.width());
    QVERIFY2(model.reads < 20, "inserting a middle row rescanned the model");
    model.insertRow(10, new QStandardItem(QStringLiteral("x")));
    model.reads = 0;
    QVERIFY(measure().width() > initial.width());
    QVERIFY2(model.reads < 20, "inserting before a measured row rescanned the model");
    model.removeRow(501);
    model.removeRow(10);
    model.reads = 0;
    QCOMPARE(measure(), initial);
    QVERIFY2(model.reads < 20, "removing middle rows rescanned the model");

    // Above the per-entry cap only the summary is kept: hits stay free and a
    // model change invalidates the summary instead of retaining per-row data.
    CountingListModel large(32769);
    QComboBox capped;
    capped.setModel(&large);
    capped.setStyle(&style);
    QStyleOptionComboBox cappedOption;
    cappedOption.initFrom(&capped);
    const auto measureCapped = [&] {
        return style.sizeFromContents(QStyle::CT_ComboBox, &cappedOption, QSize(100, 25), &capped);
    };
    const QSize cappedInitial = measureCapped();
    large.reads = 0;
    QCOMPARE(measureCapped(), cappedInitial);
    QVERIFY2(large.reads < 20, "capped summary cache still scanned the model");
    large.appendRow();
    large.reads = 0;
    QCOMPARE(measureCapped(), cappedInitial);
    QVERIFY2(large.reads < 20, "appending to a capped model rescanned it");
    large.setLongText(QString(130, QLatin1Char('W')));
    QVERIFY(measureCapped().width() > cappedInitial.width());
    large.setLongText(QString());
    QCOMPARE(measureCapped(), cappedInitial);
    large.reads = 0;
    QCOMPARE(measureCapped(), cappedInitial);
    QVERIFY2(large.reads < 20, "capped summary cache did not recover after invalidation");
}

void WinUI3DensityApiTest::comboMetricsCacheSurvivesComboDestroyedDuringInsert()
{
    WinUI3::Style style;
    CountingComboModel model;
    for (int i = 0; i < 100; ++i)
        model.appendRow(new QStandardItem(QStringLiteral("Item")));
    auto *combo = new QComboBox;
    combo->setModel(&model);
    combo->setStyle(&style);
    QStyleOptionComboBox option;
    option.initFrom(combo);
    style.sizeFromContents(QStyle::CT_ComboBox, &option, QSize(100, 25), combo);
    bool once = true;
    QObject::connect(&model, &QAbstractItemModel::rowsAboutToBeInserted, &model,
                     [combo, &once](const QModelIndex &, int, int) {
                         if (once) {
                             once = false;
                             delete combo;
                         }
                     });
    model.insertRow(50, new QStandardItem(QString(120, QLatin1Char('W'))));

    QComboBox next;
    next.setModel(&model);
    next.setStyle(&style);
    QStyleOptionComboBox nextOption;
    nextOption.initFrom(&next);
    const QSize scanned =
            style.sizeFromContents(QStyle::CT_ComboBox, &nextOption, QSize(100, 25), &next);
    model.reads = 0;
    QCOMPARE(style.sizeFromContents(QStyle::CT_ComboBox, &nextOption, QSize(100, 25), &next),
             scanned);
    QVERIFY2(model.reads < 20, "destroying a ComboBox mid-insert disabled the cache");
}

void WinUI3DensityApiTest::publicPropertyAndConstructors()
{
    WinUI3::Style style(WinUI3::ThemeMode::Light, WinUI3::DensityMode::Compact);
    QCOMPARE(style.themeMode(), WinUI3::ThemeMode::Light);
    QCOMPARE(style.densityMode(), WinUI3::DensityMode::Compact);

    WinUI3::Style densityOnly(WinUI3::DensityMode::Compact);
    QCOMPARE(densityOnly.densityMode(), WinUI3::DensityMode::Compact);

    const int propertyIndex = style.metaObject()->indexOfProperty("densityMode");
    QVERIFY(propertyIndex >= 0);
    const QMetaProperty property = style.metaObject()->property(propertyIndex);
    QVERIFY(property.hasNotifySignal());

    QSignalSpy changed(&style, &WinUI3::Style::densityChanged);
    style.setDensityMode(WinUI3::DensityMode::Standard);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.at(0).at(0).value<WinUI3::DensityMode>(), WinUI3::DensityMode::Standard);
}

void WinUI3DensityApiTest::inheritedLocalProperty()
{
    WinUI3::Style style(WinUI3::DensityMode::Standard);
    QWidget root;
    QWidget panel(&root);
    QPushButton button(&panel);
    root.setStyle(&style);

    QCOMPARE(style.effectiveDensityMode(&button), WinUI3::DensityMode::Standard);
    root.setProperty(WinUI3::Style::DensityProperty, QStringLiteral("dense"));
    QCOMPARE(style.effectiveDensityMode(&button), WinUI3::DensityMode::Compact);
    root.setProperty(WinUI3::Style::DensityProperty, QStringLiteral("normal"));
    QCOMPARE(style.effectiveDensityMode(&button), WinUI3::DensityMode::Standard);
    root.setProperty(WinUI3::Style::DensityProperty, QStringLiteral("compact"));
    QCOMPARE(style.effectiveDensityMode(&button), WinUI3::DensityMode::Compact);
    QCOMPARE(WinUI3::Style::densityMode(&button), WinUI3::DensityMode::Compact);

    WinUI3::Style::setDensityMode(&panel, WinUI3::DensityMode::Standard);
    QCOMPARE(style.effectiveDensityMode(&button), WinUI3::DensityMode::Standard);
    WinUI3::Style::clearDensityMode(&panel);
    QCOMPARE(style.effectiveDensityMode(&button), WinUI3::DensityMode::Compact);
}

void WinUI3DensityApiTest::applicationTooltipPaletteRestoration()
{
    const QPalette before = QToolTip::palette();
    QPalette custom = before;
    custom.setColor(QPalette::ToolTipText, QColor(46, 82, 133));
    QToolTip::setPalette(custom);

    WinUI3::Style style(WinUI3::ThemeMode::Dark);
    style.polish(qApp);
    QVERIFY(QToolTip::palette() != custom);
    style.unpolish(qApp);
    const QPalette restored = QToolTip::palette();

    style.polish(qApp);
    QPalette runtime = QToolTip::palette();
    runtime.setColor(QPalette::ToolTipText, QColor(117, 65, 102));
    QToolTip::setPalette(runtime);
    style.setThemeMode(WinUI3::ThemeMode::Light);
    const QPalette afterRefresh = QToolTip::palette();
    style.unpolish(qApp);
    const QPalette afterUnpolish = QToolTip::palette();
    QToolTip::setPalette(before);
    QCOMPARE(restored, custom);
    QCOMPARE(afterRefresh, runtime);
    QCOMPARE(afterUnpolish, runtime);
}

void WinUI3DensityApiTest::applicationTooltipFontRestoration()
{
    // QToolTip resolves its label font from the application font registered
    // for the "QTipLabel" class, so the 12 px ToolTipContentThemeFontSize is
    // owned here and restored like the tooltip palette: an application font
    // set before the style is restored on unpolish, and one set while the
    // style is active survives both a theme refresh and unpolish.
    const QFont before = QToolTip::font();
    QFont custom = before;
    custom.setPixelSize(21);
    QToolTip::setFont(custom);

    WinUI3::Style style(WinUI3::ThemeMode::Dark);
    style.polish(qApp);
    QCOMPARE(QToolTip::font().pixelSize(), WinUI3::Private::TooltipContentFontSize);
    style.unpolish(qApp);
    QCOMPARE(QToolTip::font(), custom);

    style.polish(qApp);
    QFont runtime = QToolTip::font();
    runtime.setPixelSize(19);
    QToolTip::setFont(runtime);
    style.setThemeMode(WinUI3::ThemeMode::Light);
    const QFont afterRefresh = QToolTip::font();
    style.unpolish(qApp);
    const QFont afterUnpolish = QToolTip::font();
    QToolTip::setFont(before);
    QCOMPARE(afterRefresh, runtime);
    QCOMPARE(afterUnpolish, runtime);
}

void WinUI3DensityApiTest::applicationFontOverrideSurvivesUnpolish()
{
    const QFont before = qApp->font();
    WinUI3::Style style(WinUI3::ThemeMode::Light);
    style.polish(qApp);
    QVERIFY(qApp->font() != before);
    style.unpolish(qApp);
    QCOMPARE(qApp->font(), before);

    style.polish(qApp);
    QFont custom = qApp->font();
    custom.setPixelSize(23);
    qApp->setFont(custom);
    style.unpolish(qApp);
    const QFont after = qApp->font();
    qApp->setFont(before);
    QCOMPARE(after, custom);
}

void WinUI3DensityApiTest::applicationPaletteOverrideSurvivesThemeAndUnpolish()
{
    const QPalette before = qApp->palette();
    WinUI3::Style style(WinUI3::ThemeMode::Light);
    style.polish(qApp);
    style.unpolish(qApp);
    QCOMPARE(qApp->palette(), before);
    style.polish(qApp);
    QLineEdit editor;
    editor.setStyle(&style);
    editor.show();

    QPalette custom = qApp->palette();
    const QColor userText(44, 93, 137);
    custom.setColor(QPalette::Text, userText);
    qApp->setPalette(custom);
    style.setThemeMode(WinUI3::ThemeMode::Dark);
    const QColor afterTheme = qApp->palette().color(QPalette::Text);
    const QColor editorAfterTheme = editor.palette().color(QPalette::Text);
    style.unpolish(qApp);
    const QColor afterUnpolish = qApp->palette().color(QPalette::Text);
    qApp->setPalette(before);
    QCOMPARE(afterTheme, userText);
    QCOMPARE(editorAfterTheme, userText);
    QCOMPARE(afterUnpolish, userText);
}

void WinUI3DensityApiTest::largeFontControlSizing_data()
{
    QTest::addColumn<bool>("compact");
    QTest::newRow("standard") << false;
    QTest::newRow("compact") << true;
}

void WinUI3DensityApiTest::largeFontControlSizing()
{
    QFETCH(bool, compact);
    WinUI3::Style style(WinUI3::ThemeMode::Light,
                        compact ? WinUI3::DensityMode::Compact : WinUI3::DensityMode::Standard);
    QWidget parent;
    parent.setStyle(&style);
    QFont large = parent.font();
    large.setPixelSize(28);

    QPushButton button(QStringLiteral("Large font"), &parent);
    QLineEdit editor(&parent);
    QComboBox combo(&parent);
    QTabBar tabs(&parent);
    combo.addItem(QStringLiteral("Large font"));
    tabs.addTab(QStringLiteral("Large font"));
    for (QWidget *widget : { static_cast<QWidget *>(&button), static_cast<QWidget *>(&editor),
                             static_cast<QWidget *>(&combo), static_cast<QWidget *>(&tabs) }) {
        widget->setStyle(&style);
        widget->setFont(large);
    }
    const int inkHeight = QFontMetrics(large).height();
    QVERIFY2(button.sizeHint().height() >= inkHeight + 12, "button clips the supplied font");
    QVERIFY2(editor.sizeHint().height() >= inkHeight + (compact ? 8 : 12),
             "TextBox clips the supplied font");
    QVERIFY2(combo.sizeHint().height() >= inkHeight + (compact ? 8 : 12),
             "ComboBox clips the supplied font");
    QVERIFY2(tabs.sizeHint().height() >= inkHeight + 8, "TabView clips the supplied font");

    QTableView table(&parent);
    table.setStyle(&style);
    table.horizontalHeader()->setStyle(&style);
    table.horizontalHeader()->setFont(large);
    QStyleOptionTab tabOption;
    tabOption.initFrom(&tabs);
    tabOption.rect = QRect(0, 0, 240, 70);
    tabOption.text = QStringLiteral("Typography");
    tabOption.state |= QStyle::State_Selected;
    QStyleOptionHeader headerOption;
    headerOption.initFrom(table.horizontalHeader());
    headerOption.rect = tabOption.rect;
    headerOption.text = tabOption.text;
    QCOMPARE(tabOption.fontMetrics.height(), inkHeight);
    QCOMPARE(headerOption.fontMetrics.height(), inkHeight);
    QCOMPARE(style.sizeFromContents(QStyle::CT_HeaderSection, &headerOption, QSize(80, inkHeight),
                                    table.horizontalHeader())
                     .height(),
             qMax(compact ? 24 : 32, inkHeight + (compact ? 4 : 8)));
    QCOMPARE(style.sizeFromContents(QStyle::CT_ItemViewItem, &headerOption, QSize(80, inkHeight),
                                    &table)
                     .height(),
             qMax(compact ? 28 : 36, inkHeight));

    const auto paintedInkHeight = [&](QStyle::ControlElement element, const QStyleOption &option,
                                      QWidget *target) {
        QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        QPainter painter(&image);
        style.drawControl(element, &option, &painter, target);
        painter.end();
        int first = image.height();
        int last = -1;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                if (pixel.red() < 180 && pixel.green() < 180 && pixel.blue() < 180) {
                    first = qMin(first, y);
                    last = qMax(last, y);
                }
            }
        }
        return last - first + 1;
    };
    QVERIFY2(paintedInkHeight(QStyle::CE_TabBarTabLabel, tabOption, &tabs) >= 17,
             "TabView still paints its 12 px font despite an explicit large font");
    QVERIFY2(paintedInkHeight(QStyle::CE_HeaderLabel, headerOption, table.horizontalHeader()) >= 17,
             "header still paints its 12 px font despite an explicit large font");
}

void WinUI3DensityApiTest::verticalSizeHints_data()
{
    QTest::addColumn<bool>("compact");
    QTest::addColumn<bool>("progress");
    QTest::newRow("slider-standard") << false << false;
    QTest::newRow("slider-compact") << true << false;
    QTest::newRow("progress-standard") << false << true;
    QTest::newRow("progress-compact") << true << true;
}

void WinUI3DensityApiTest::verticalSizeHints()
{
    QFETCH(bool, compact);
    QFETCH(bool, progress);
    WinUI3::Style style(WinUI3::ThemeMode::Light,
                        compact ? WinUI3::DensityMode::Compact : WinUI3::DensityMode::Standard);
    QWidget parent;
    parent.setStyle(&style);
    if (progress) {
        QProgressBar horizontal(&parent), vertical(&parent);
        horizontal.setStyle(&style);
        vertical.setStyle(&style);
        horizontal.setTextVisible(false);
        vertical.setTextVisible(false);
        vertical.setOrientation(Qt::Vertical);
        QCOMPARE(vertical.sizeHint(), horizontal.sizeHint().transposed());
    } else {
        QSlider horizontal(Qt::Horizontal, &parent), vertical(Qt::Vertical, &parent);
        horizontal.setStyle(&style);
        vertical.setStyle(&style);
        QCOMPARE(vertical.sizeHint(), horizontal.sizeHint().transposed());
    }
}

void WinUI3DensityApiTest::runtimeInvalidatesLayout()
{
    WinUI3::Style style;
    DensityApiLayoutProbe root;
    QVBoxLayout layout(&root);
    QPushButton button;
    layout.addWidget(&button);
    root.setStyle(&style);
    root.show();
    QCoreApplication::processEvents();
    root.layoutRequests = 0;

    style.setDensityMode(WinUI3::DensityMode::Compact);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QVERIFY(root.layoutRequests > 0);

    root.layoutRequests = 0;
    root.setProperty(WinUI3::Style::DensityProperty, QStringLiteral("standard"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QVERIFY(root.layoutRequests > 0);
}

void WinUI3DensityApiTest::densityChangeSurvivesChildDeletion()
{
    WinUI3::Style style;
    QWidget panel;
    panel.setStyle(&style);
    auto *layout = new QVBoxLayout(&panel);
    auto *first = new DeletingDensityHeader(Qt::Horizontal, &panel);
    auto *victim = new QHeaderView(Qt::Horizontal, &panel);
    layout->addWidget(first);
    layout->addWidget(victim);
    panel.show();
    QCoreApplication::processEvents();
    first->victim = victim;
    first->armed = true;
    WinUI3::Style::setDensityMode(&panel, WinUI3::DensityMode::Compact);
    QVERIFY(first->victim.isNull());
}

void WinUI3DensityApiTest::splitButtonMenuWidthMatchesPinnedTemplate()
{
    WinUI3::Style style;
    QToolButton tool;
    tool.setStyle(&style);
    tool.resize(100, 32);
    QStyleOptionToolButton option;
    option.initFrom(&tool);
    option.rect = tool.rect();
    option.features = QStyleOptionToolButton::MenuButtonPopup;
    option.subControls = QStyle::SC_ToolButton | QStyle::SC_ToolButtonMenu;
    for (const WinUI3::DensityMode density :
         { WinUI3::DensityMode::Standard, WinUI3::DensityMode::Compact }) {
        style.setDensityMode(density);
        const QRect menu = style.subControlRect(QStyle::CC_ToolButton, &option,
                                                QStyle::SC_ToolButtonMenu, &tool);
        QCOMPARE(menu.width(), 23);
    }
    style.setDensityMode(WinUI3::DensityMode::Standard);
}

void WinUI3DensityApiTest::geometryContractsAndInvariants()
{
    WinUI3::Style style;
    QWidget root;
    root.setStyle(&style);

    QLineEdit line(&root);
    QComboBox combo(&root);
    QPushButton button(QStringLiteral("Button"), &root);
    QSpinBox spin(&root);
    QDateEdit date(&root);
    QMenuBar menuBar(&root);
    QMenu menu(&root);
    QListView list(&root);
    QTreeView tree(&root);
    QTableView table(&root);

    QStyleOptionFrame frame;
    frame.initFrom(&line);
    QStyleOptionComboBox comboOption;
    comboOption.initFrom(&combo);
    QStyleOptionButton buttonOption;
    buttonOption.initFrom(&button);
    QStyleOptionSpinBox spinOption;
    spinOption.initFrom(&spin);
    QStyleOptionSpinBox dateOption;
    dateOption.initFrom(&date);
    QStyleOptionMenuItem menuOption;
    menuOption.initFrom(&menu);
    menuOption.menuItemType = QStyleOptionMenuItem::Normal;
    menuOption.text = QStringLiteral("Menu item");
    QStyleOption generic;
    generic.initFrom(&root);

    const QSize content(64, 16);
    const QSize standardLine = style.sizeFromContents(QStyle::CT_LineEdit, &frame, content, &line);
    const QSize standardCombo =
            style.sizeFromContents(QStyle::CT_ComboBox, &comboOption, content, &combo);
    const QSize standardMenuBar =
            style.sizeFromContents(QStyle::CT_MenuBarItem, &generic, content, &menuBar);
    const QSize standardList =
            style.sizeFromContents(QStyle::CT_ItemViewItem, &generic, content, list.viewport());
    const QSize standardTree =
            style.sizeFromContents(QStyle::CT_ItemViewItem, &generic, content, tree.viewport());

    const QSize invariantButton =
            style.sizeFromContents(QStyle::CT_PushButton, &buttonOption, content, &button);
    const QSize standardSpin =
            style.sizeFromContents(QStyle::CT_SpinBox, &spinOption, content, &spin);
    const QSize standardDate =
            style.sizeFromContents(QStyle::CT_SpinBox, &dateOption, content, &date);
    const QSize standardMenu =
            style.sizeFromContents(QStyle::CT_MenuItem, &menuOption, content, &menu);
    const QSize invariantTable =
            style.sizeFromContents(QStyle::CT_ItemViewItem, &generic, content, table.viewport());
    const QSize invariantHeader = style.sizeFromContents(QStyle::CT_HeaderSection, &generic,
                                                         content, table.horizontalHeader());
    const int invariantButtonMargin = style.pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button);
    const int invariantHeaderDefault = style.pixelMetric(
            QStyle::PM_HeaderDefaultSectionSizeVertical, nullptr, table.horizontalHeader());

    root.setProperty(WinUI3::Style::DensityProperty, QStringLiteral("compact"));

    QCOMPARE(standardLine.height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_LineEdit, &frame, content, &line).height(), 24);
    QCOMPARE(standardCombo.height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_ComboBox, &comboOption, content, &combo).height(),
             24);
    QCOMPARE(standardMenuBar.height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_MenuBarItem, &generic, content, &menuBar).height(),
             24);
    QCOMPARE(standardList.height(), 40);
    QCOMPARE(style.sizeFromContents(QStyle::CT_ItemViewItem, &generic, content, list.viewport())
                     .height(),
             32);
    QCOMPARE(standardTree.height(), 28);
    QCOMPARE(style.sizeFromContents(QStyle::CT_ItemViewItem, &generic, content, tree.viewport())
                     .height(),
             24);
    QCOMPARE(standardDate.height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_SpinBox, &dateOption, content, &date).height(), 24);
    QCOMPARE(standardSpin.height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_SpinBox, &spinOption, content, &spin).height(), 24);
    QCOMPARE(standardMenu.height(), 36);
    // Extension (not in WinUI Compact Sizing): Compact menu-popup rows
    // shrink 36 -> 32 like list rows.
    QCOMPARE(style.sizeFromContents(QStyle::CT_MenuItem, &menuOption, content, &menu).height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_PushButton, &buttonOption, content, &button),
             invariantButton);
    QCOMPARE(invariantTable.height(), 36);
    QCOMPARE(style.sizeFromContents(QStyle::CT_ItemViewItem, &generic, content, table.viewport())
                     .height(),
             28);
    QCOMPARE(invariantHeader.height(), 32);
    QCOMPARE(style.sizeFromContents(QStyle::CT_HeaderSection, &generic, content,
                                    table.horizontalHeader())
                     .height(),
             24);
    QCOMPARE(invariantHeaderDefault, 36);
    QCOMPARE(invariantButtonMargin, 8);
    QCOMPARE(style.pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button), invariantButtonMargin);
    QCOMPARE(style.pixelMetric(QStyle::PM_HeaderDefaultSectionSizeVertical, nullptr,
                               table.horizontalHeader()),
             28);
}

void WinUI3DensityApiTest::navigationViewRelayoutsAtRuntime()
{
    WinUI3::Style style;
    WinUI3::NavigationView navigation;
    navigation.setStyle(&style);
    navigation.navigationList()->setStyle(&style);
    navigation.addPage(new QWidget, QIcon(), QStringLiteral("Page"));
    navigation.show();
    QCoreApplication::processEvents();
    QCOMPARE(navigation.navigationList()->sizeHintForRow(0), 40);

    navigation.setProperty(WinUI3::Style::DensityProperty, QStringLiteral("compact"));
    QCoreApplication::processEvents();
    QCOMPARE(navigation.navigationList()->sizeHintForRow(0), 32);
}

void WinUI3DensityApiTest::spinBoxPrefixSuffixSizingContract()
{
    // Gallery affix rows (user 2026-09-11): "Distance remaining: 42" etc.
    // render truncated — the closed text elides inside the edit field.
    // Qt offers CT_SpinBox only the value-digit extent; prefix/suffix are
    // extra ink the style hint must cover. Same state, two assertions:
    // hint width covers prefix + max value + suffix, and the shown text
    // fits the edit slot unelided.
    WinUI3::Style style(WinUI3::ThemeMode::Light);
    struct Case
    {
        QString prefix;
        QString suffix;
    };
    for (const Case &affix :
         { Case{ QStringLiteral("Distance remaining: "), QString() },
           Case{ QString(), QStringLiteral(" kilometers per hour") },
           Case{ QStringLiteral("Estimated total: "), QStringLiteral(" megabytes remaining") } }) {
        QSpinBox spin;
        spin.setStyle(&style);
        spin.setRange(0, 9999);
        spin.setPrefix(affix.prefix);
        spin.setSuffix(affix.suffix);
        spin.setValue(9999);
        spin.ensurePolished();
        const QString shown = spin.text();
        const int textWidth = spin.fontMetrics().horizontalAdvance(shown);
        const int hint = spin.sizeHint().width();
        QVERIFY2(hint >= textWidth,
                 qPrintable(QStringLiteral("hint %1 < shown '%2' %3")
                                    .arg(hint)
                                    .arg(shown)
                                    .arg(textWidth)));
        spin.resize(hint, 32);
        QStyleOptionSpinBox option;
        option.initFrom(&spin);
        option.frame = true;
        option.buttonSymbols = spin.buttonSymbols();
        const QRect slot = style.subControlRect(QStyle::CC_SpinBox, &option,
                                                QStyle::SC_SpinBoxEditField, &spin);
        QCOMPARE(spin.fontMetrics().elidedText(shown, Qt::ElideRight, slot.width()), shown);
    }
}

void WinUI3DensityApiTest::comboClosedTextContracts()
{
    {
        // Closed-label slot must cover the longest item (moved from interaction binary).
        WinUI3::Style comboStyle(WinUI3::ThemeMode::Light);
        QComboBox combo;
        combo.setStyle(&comboStyle);
        combo.setSizeAdjustPolicy(QComboBox::AdjustToContents);
        combo.addItems({ QStringLiteral("Standard density"), QStringLiteral("Compact density") });
        combo.setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        combo.ensurePolished();
        const int longest =
                combo.fontMetrics().horizontalAdvance(QStringLiteral("Standard density"));
        QStyleOptionComboBox offer;
        offer.initFrom(&combo);
        const QSize hint = combo.style()->sizeFromContents(QStyle::CT_ComboBox, &offer,
                                                           QSize(longest - 4, 16), &combo);
        combo.resize(hint.width(), 32);
        QStyleOptionComboBox option;
        option.initFrom(&combo);
        option.rect = combo.rect();
        option.currentText = combo.currentText();
        const QRect slot = combo.style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                         QStyle::SC_ComboBoxEditField, &combo);
        QVERIFY2(slot.width() >= longest,
                 qPrintable(QStringLiteral("slot %1 < text %2").arg(slot.width()).arg(longest)));
    }
    {
        // Icon rows reserve 16 px + 8 px gap in CE_ComboBoxLabel; the hint must cover it.
        WinUI3::Style comboStyle(WinUI3::ThemeMode::Light);
        QComboBox combo;
        combo.setStyle(&comboStyle);
        combo.setSizeAdjustPolicy(QComboBox::AdjustToContents);
        combo.addItem(QIcon(), QStringLiteral("Document"));
        combo.addItem(QIcon(), QStringLiteral("Folder"));
        combo.setItemIcon(0, comboStyle.standardIcon(QStyle::SP_FileIcon));
        combo.setItemIcon(1, comboStyle.standardIcon(QStyle::SP_DirIcon));
        combo.setCurrentIndex(0);
        combo.setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        combo.ensurePolished();
        combo.resize(combo.sizeHint().width(), 32);
        QStyleOptionComboBox option;
        option.initFrom(&combo);
        option.rect = combo.rect();
        option.currentText = combo.currentText();
        option.currentIcon = combo.itemIcon(combo.currentIndex());
        option.iconSize = QSize(16, 16);
        const QRect slot = combo.style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                         QStyle::SC_ComboBoxEditField, &combo);
        const int textWidth = combo.fontMetrics().horizontalAdvance(combo.currentText());
        const int textSlot = slot.width() - 16 - 8;
        QVERIFY2(textSlot >= textWidth,
                 qPrintable(QStringLiteral("text slot %1 < text %2 (slot %3)")
                                    .arg(textSlot)
                                    .arg(textWidth)
                                    .arg(slot.width())));
    }
}

void WinUI3DensityApiTest::nullOptionGeometryContracts()
{
    // Null-option entry guards: complexControlRect() returns std::nullopt
    // and subControlRect() returns an empty rect instead of dereferencing
    // the option; hit-testing a null option reports SC_None.
    WinUI3::Style style(WinUI3::ThemeMode::Light);
    QCOMPARE(style.subControlRect(QStyle::CC_ComboBox, nullptr, QStyle::SC_ComboBoxEditField,
                                  nullptr),
             QRect());
    QCOMPARE(style.subControlRect(QStyle::CC_ToolButton, nullptr, QStyle::SC_ToolButtonMenu,
                                  nullptr),
             QRect());
    QCOMPARE(
            style.subControlRect(QStyle::CC_SpinBox, nullptr, QStyle::SC_SpinBoxEditField, nullptr),
            QRect());
    QCOMPARE(style.hitTestComplexControl(QStyle::CC_ComboBox, nullptr, QPoint(4, 4), nullptr),
             QStyle::SC_None);
    QCOMPARE(style.hitTestComplexControl(QStyle::CC_SpinBox, nullptr, QPoint(4, 4), nullptr),
             QStyle::SC_None);
    QWidget popup(nullptr, Qt::Popup);
    QCOMPARE(style.subElementRect(QStyle::SE_ItemViewItemText, nullptr, &popup), QRect());
    // Same-state sanity: a valid option still resolves a non-empty slot
    // inside the offered rect.
    QStyleOptionComboBox option;
    option.rect = QRect(0, 0, 120, 32);
    const QRect slot = style.subControlRect(QStyle::CC_ComboBox, &option,
                                            QStyle::SC_ComboBoxEditField, nullptr);
    QVERIFY(!slot.isEmpty());
    QVERIFY(option.rect.contains(slot));
}

void WinUI3DensityApiTest::nullWidgetComplexPaintContracts()
{
    // Null-widget paint guards: CC_ComboBox must not dereference the widget
    // (order-fixed widget check before paintsDirectlyOnBackdrop) and the
    // CE_CheckBox label path must fall back to QApplication::font(). The
    // toggle-switch label path shares that same fallback pattern but is
    // only reachable with a live toggle widget (toggleSwitch(widget)
    // requires a QCheckBox), so the null-widget render below pins the
    // shared contract on the reachable check path. Exercise both with a
    // null widget; pair each render with a geometry QCOMPARE on the same
    // state.
    WinUI3::Style style(WinUI3::ThemeMode::Light);
    QStyleOptionComboBox combo;
    combo.rect = QRect(0, 0, 120, 32);
    combo.state |= QStyle::State_Enabled;
    combo.subControls = QStyle::SC_All;
    QImage comboImage(combo.rect.size(), QImage::Format_ARGB32_Premultiplied);
    comboImage.fill(Qt::transparent);
    {
        QPainter painter(&comboImage);
        style.drawComplexControl(QStyle::CC_ComboBox, &combo, &painter, nullptr);
    }
    QVERIFY(!comboImage.isNull());
    QCOMPARE(comboImage.size(), combo.rect.size());
    const QRect comboSlot = style.subControlRect(QStyle::CC_ComboBox, &combo,
                                                 QStyle::SC_ComboBoxEditField, nullptr);
    QVERIFY(!comboSlot.isEmpty());
    QVERIFY(combo.rect.contains(comboSlot));

    // CE_CheckBox with a null widget takes the check/radio label path,
    // which already falls back to QApplication::font() for the same
    // null-widget contract the toggle path now mirrors.
    QStyleOptionButton check;
    check.rect = QRect(0, 0, 120, 32);
    check.state |= QStyle::State_Enabled;
    check.text = QStringLiteral("Option");
    QImage checkImage(check.rect.size(), QImage::Format_ARGB32_Premultiplied);
    checkImage.fill(Qt::transparent);
    {
        QPainter painter(&checkImage);
        style.drawControl(QStyle::CE_CheckBox, &check, &painter, nullptr);
    }
    QVERIFY(!checkImage.isNull());
    QCOMPARE(checkImage.size(), check.rect.size());
    QCOMPARE(check.text, QStringLiteral("Option"));
}

void WinUI3DensityApiTest::pluginAliases()
{
    const QStringList keys = QStyleFactory::keys();
    if (!keys.contains(QStringLiteral("winui3"), Qt::CaseInsensitive)
        || !keys.contains(QStringLiteral("winui3compact"), Qt::CaseInsensitive)) {
        QSKIP("The optional WinUI3 style plugin is not available");
    }
    QScopedPointer<QStyle> standard(QStyleFactory::create(QStringLiteral("winui3")));
    QScopedPointer<QStyle> compact(QStyleFactory::create(QStringLiteral("winui3compact")));
    QVERIFY(standard);
    QVERIFY(compact);
    // The plugin embeds the implementation (issue #70), so in this process it
    // carries its own WinUI3::Style::staticMetaObject. qobject_cast would
    // compare metaobject pointers from different copies and always fail.
    // Read the documented Q_PROPERTY by name instead; the enum's integer
    // value is the stable contract for both aliases.
    QCOMPARE(standard->property("densityMode").toInt(), int(WinUI3::DensityMode::Standard));
    QCOMPARE(compact->property("densityMode").toInt(), int(WinUI3::DensityMode::Compact));
}

QTEST_MAIN(WinUI3DensityApiTest)
#include "tst_winui3density_api.moc"
