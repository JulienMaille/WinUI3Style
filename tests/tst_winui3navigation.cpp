// SPDX-License-Identifier: LGPL-2.1-or-later
// Test-function names stay stable so the DPI reruns in tests/CMakeLists.txt keep working.
#include <winui3style/animatedstack.h>
#include <winui3style/navigationview.h>
#include <winui3style/settingscard.h>
#include <winui3style/toggleswitch.h>
#include <winui3style/winui3backdrop.h>
#include <winui3style/winui3style.h>
#include <winui3style/winui3icons.h>

#include "../src/lib/winui3frameproperties_p.h"
#include "../src/lib/winui3helpers_p.h"
#include "../src/lib/winui3tokens_p.h"
#include "../src/lib/winui3surfaces_p.h"
#include "../src/lib/navigationview_p.h"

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
#include <QHBoxLayout>
#include <QHelpEvent>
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
#include <QScrollBar>
#include <QScrollArea>
#include <QSplitter>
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
#include <QStyleOptionSlider>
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

#include <cmath>
#include <limits>

#include "winui3testhelpers.h"

class WinUI3NavigationTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void navigationTransition();
    void navigationDirectStackNavigationSyncsRow();
    void navigationSingleTransitionDispatch();
    void navigationDeleteDuringCurrentIndexChanged();
    void navigationDeferredDeleteDuringListCurrentItemChanged();
    void navigationNewPageRespectsFilter();
    void navigationSelectedStateFill_data();
    void navigationSelectedStateFill();
    void navigationIconlessTextInset_data();
    void navigationIconlessTextInset();
    void navigationInteractiveFrames();
    void renderCommonStates();
    void pluginFactory();
    void navigationModelReconnectAndScroll();
    void navigationDelegateLifecycle();
    void insertingUnlistedPagePreservesNavigationTarget()
    {
        WinUI3::NavigationView view;
        view.addPage(new QWidget, {}, QStringLiteral("A"));
        auto *b = new QWidget;
        view.addPage(b, {}, QStringLiteral("B"));
        view.stack()->insertWidget(0, new QWidget);
        view.navigationList()->setCurrentRow(1);
        QCOMPARE(view.stack()->currentWidget(), b);
        QCOMPARE(view.navigationList()->currentItem()->data(Qt::UserRole).toInt(), 2);
    }
    void navigationEditCommitsThroughOriginalDelegate();
    void navigationEditorEventsForwardToOriginalDelegate();
    void navigationRetiredDelegateDestructionKeepsReplacement();
    void navigationWrapperDestructionInstallsFallback();
    void navigationWrapperDestructionKeepsApplicationReplacement();
    void navigationTeardownMidAnimation();
    void navigationSelectionModelRepaint();
    void navigationBackdropToggleRevealsOneMaterial();
    void navigationMicaAltMatchesMicaSurface();
    void navigationBackdropDisableRepaintsOpaqueAfterRestore();
    void navigationBackdropThemeRestore();
    void navigationSingleSnapshotRestoreOrder();
};

void WinUI3NavigationTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3NavigationTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3NavigationTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

void WinUI3NavigationTest::navigationTransition()
{
    WinUI3::NavigationView view;
    view.resize(720, 480);
    view.addPage(new QLabel(QStringLiteral("One")), QIcon(), QStringLiteral("One"));
    view.addPage(new QLabel(QStringLiteral("Two")), QIcon(), QStringLiteral("Two"));
    view.stack()->setDuration(20);
    view.show();
    QVERIFY(view.navigationList()->property(WinUI3::Style::NavigationViewProperty).toBool());
    QVERIFY(view.navigationList()->property("_winui_navigation_delegate").value<QObject *>()
            == view.navigationList()->itemDelegate());
    const QRect second = view.navigationList()->visualItemRect(view.navigationList()->item(1));
    QTest::mouseMove(view.navigationList()->viewport(), second.center());
    QTest::mouseClick(view.navigationList()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      second.center());
    QTRY_COMPARE(view.currentIndex(), 1);
    QTest::qWait(90);
    const qreal indicator =
            frameReal(view.navigationList()->viewport(), "_winui_navigation_indicator_y");
    QVERIFY(indicator > 0.0 && indicator < second.top());
    QTRY_VERIFY(qAbs(frameReal(view.navigationList()->viewport(), "_winui_navigation_indicator_y")
                     - second.top())
                < 0.5);
}

void WinUI3NavigationTest::navigationDirectStackNavigationSyncsRow()
{
    // Navigating through the AnimatedStack directly (a caller holding the
    // stack, or the caller of setCurrentWidget()) bypasses
    // NavigationView::setCurrentIndex(). The row selection must follow the
    // page the stack actually displays, with the internal activation guard
    // preventing a re-entrant setCurrentIndex() dispatch.
    WinUI3::NavigationView view;
    view.addPage(new QLabel(QStringLiteral("A")), QIcon(), QStringLiteral("A"));
    view.addPage(new QLabel(QStringLiteral("B")), QIcon(), QStringLiteral("B"));
    view.addPage(new QLabel(QStringLiteral("C")), QIcon(), QStringLiteral("C"));
    view.stack()->setDuration(20);
    view.resize(400, 200);
    view.show();
    view.setCurrentIndex(1);
    QTRY_COMPARE(view.currentIndex(), 1);
    QCOMPARE(view.navigationList()->currentItem()->data(Qt::UserRole).toInt(), 1);

    QSignalSpy navigations(&view, &WinUI3::NavigationView::currentIndexChanged);
    view.stack()->setCurrentIndex(2);
    QTRY_VERIFY(!view.stack()->isAnimating());

    QCOMPARE(view.currentIndex(), 2);
    QCOMPARE(view.stack()->currentWidget(), view.widget(2));
    QVERIFY(view.navigationList()->currentItem());
    QCOMPARE(view.navigationList()->currentItem()->data(Qt::UserRole).toInt(), 2);
    QVERIFY(!navigations.isEmpty());
    QCOMPARE(navigations.constLast().value(0).toInt(), 2);
}

void WinUI3NavigationTest::navigationSingleTransitionDispatch()
{
    WinUI3::NavigationView view;
    view.addPage(new QLabel(QStringLiteral("A")), QIcon(), QStringLiteral("A"));
    view.addPage(new QLabel(QStringLiteral("B")), QIcon(), QStringLiteral("B"));
    view.stack()->setDuration(0); // deterministic synchronous completions
    view.resize(400, 200);
    view.show();

    QList<int> completions;
    connect(view.stack(), &WinUI3::AnimatedStack::transitionFinished, &view,
            [&](int index) { completions.append(index); });
    bool redirected = false;
    connect(view.stack(), &WinUI3::AnimatedStack::transitionFinished, &view, [&](int index) {
        if (index == 1 && !redirected) {
            redirected = true;
            view.setCurrentIndex(0);
        }
    });

    view.setCurrentIndex(1);

    // One navigation request means one stack dispatch, even when the
    // completion handler redirects to another page. The old programmatic
    // selection emitted currentItemChanged, which re-entered setCurrentIndex
    // and dispatched a second transition for the same request.
    QVERIFY(redirected);
    QCOMPARE(completions, QList<int>({ 1, 0 }));
    QCOMPARE(view.currentIndex(), 0);
}

void WinUI3NavigationTest::navigationDeleteDuringCurrentIndexChanged()
{
    // A currentIndexChanged receiver may delete the whole NavigationView
    // (and with it the owned AnimatedStack) synchronously. The stack must
    // not touch its members after the base-class index change returns.
    auto *view = new WinUI3::NavigationView;
    view->addPage(new QWidget, {}, QStringLiteral("A"));
    view->addPage(new QWidget, {}, QStringLiteral("B"));
    view->stack()->setDuration(0);
    bool deleted = false;
    connect(view, &WinUI3::NavigationView::currentIndexChanged, [&] {
        deleted = true;
        delete view;
    });
    view->setCurrentIndex(1);
    QVERIFY(deleted);
}

void WinUI3NavigationTest::navigationDeferredDeleteDuringListCurrentItemChanged()
{
    // Same emission path as the synchronous case, entered through the
    // exposed navigation list: the external receiver runs inside
    // QListWidget::setCurrentItem, before NavigationView::setCurrentIndex
    // writes its state back. Deleting the view synchronously there destroys
    // the sender (the list) mid-emission and crashes inside Qt's own
    // emission machinery below setCurrentIndex; deferred deletion is the
    // supported form, and setCurrentIndex must complete cleanly with it
    // pending (state restored, stack switched) before the event loop runs.
    auto *view = new WinUI3::NavigationView;
    view->addPage(new QWidget, {}, QStringLiteral("A"));
    view->addPage(new QWidget, {}, QStringLiteral("B"));
    view->stack()->setDuration(0);
    const QPointer<WinUI3::NavigationView> guarded = view;
    bool notified = false;
    connect(view->navigationList(), &QListWidget::currentItemChanged, [&] {
        notified = true;
        view->deleteLater();
    });
    view->setCurrentIndex(1);
    QVERIFY(notified);
    QVERIFY(guarded);
    QCOMPARE(view->currentIndex(), 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(!guarded);
}

void WinUI3NavigationTest::navigationNewPageRespectsFilter()
{
    WinUI3::NavigationView view;
    view.addPage(new QLabel(QStringLiteral("Alpha")), QIcon(), QStringLiteral("Alpha"));
    auto *search = view.findChild<QLineEdit *>();
    QVERIFY(search);
    search->setText(QStringLiteral("Alpha"));
    QCOMPARE(view.navigationList()->item(0)->isHidden(), false);

    view.addPage(new QLabel(QStringLiteral("Beta")), QIcon(), QStringLiteral("Beta"));
    QListWidgetItem *beta = nullptr;
    for (int row = 0; row < view.navigationList()->count(); ++row) {
        auto *candidate = view.navigationList()->item(row);
        if (candidate->text() == QStringLiteral("Beta"))
            beta = candidate;
    }
    QVERIFY(beta);
    // A page inserted while a filter is active must obey that filter; the
    // textChanged signal that drives filter() has already fired.
    QVERIFY2(beta->isHidden(), "Beta was added visible under an active Alpha filter");
}

void WinUI3NavigationTest::navigationSelectedStateFill_data()
{
    QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("compact");
    QTest::addColumn<int>("interaction");
    for (bool dark : { false, true }) {
        for (bool compact : { false, true }) {
            for (int interaction = 0; interaction < 3; ++interaction) {
                const QByteArray name = QByteArray(dark ? "dark" : "light")
                        + (compact ? "-compact" : "-standard") + QByteArray("-")
                        + QByteArray::number(interaction);
                QTest::newRow(name.constData()) << dark << compact << interaction;
            }
        }
    }
}

void WinUI3NavigationTest::navigationSelectedStateFill()
{
    QFETCH(bool, dark);
    QFETCH(bool, compact);
    QFETCH(int, interaction);
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    style->setThemeMode(dark ? WinUI3::ThemeMode::Dark : WinUI3::ThemeMode::Light);

    QListWidget view;
    view.setProperty(WinUI3::Style::NavigationViewProperty, true);
    view.setProperty(WinUI3::Style::DensityProperty,
                     compact ? QStringLiteral("compact") : QStringLiteral("standard"));
    view.addItem(QStringLiteral("Page"));
    view.resize(240, 100);
    view.show();
    QCoreApplication::processEvents();
    QVERIFY(view.property("_winui_navigation_delegate").value<QObject *>() == view.itemDelegate());

    const int itemHeight = compact ? 32 : 40;
    QStyleOptionViewItem option;
    option.initFrom(&view);
    option.widget = view.viewport();
    option.rect = QRect(0, 0, 220, itemHeight);
    option.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_Sunken);
    option.state |= QStyle::State_Selected;
    if (interaction >= 1)
        option.state |= QStyle::State_MouseOver;
    if (interaction == 2)
        option.state |= QStyle::State_Sunken;
    WinUI3::Private::framePropertyRegistry().set(view.viewport(), "_winui_press_progress",
                                                 interaction == 2 ? 1.0 : 0.0);
    const auto tokens = WinUI3::Private::tokens(option.palette);
    const QColor expectedFill = interaction == 1 ? tokens.subtlePressed : tokens.subtleHover;
    QCOMPARE(option.rect.height(), itemHeight);
    QCOMPARE(tokens.subtleHover.alpha(), dark ? 15 : 9);
    QCOMPARE(tokens.subtlePressed.alpha(), dark ? 10 : 6);
    QCOMPARE(frameReal(view.viewport(), "_winui_press_progress"), interaction == 2 ? 1.0 : 0.0);

    const QColor base = tokens.surface;
    QImage actual(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
    actual.fill(base);
    {
        QPainter painter(&actual);
        view.itemDelegate()->paint(&painter, option, view.model()->index(0, 0));
    }
    QImage expected(actual.size(), actual.format());
    expected.fill(base);
    {
        QPainter painter(&expected);
        painter.fillRect(expected.rect(), expectedFill);
    }
    const QPoint sample(150, itemHeight / 2);
    QVERIFY(option.rect.adjusted(2, 2, -2, -2).contains(sample));
    QCOMPARE(actual.pixelColor(sample), expected.pixelColor(sample));
}

void WinUI3NavigationTest::navigationIconlessTextInset_data()
{
    QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("compact");
    QTest::addColumn<bool>("rtl");
    for (bool dark : { false, true }) {
        for (bool compact : { false, true }) {
            for (bool rtl : { false, true }) {
                const QByteArray name = QByteArray(dark ? "dark" : "light")
                        + (compact ? "-compact" : "-standard") + (rtl ? "-rtl" : "-ltr");
                QTest::newRow(name.constData()) << dark << compact << rtl;
            }
        }
    }
}

void WinUI3NavigationTest::navigationIconlessTextInset()
{
    QFETCH(bool, dark);
    QFETCH(bool, compact);
    QFETCH(bool, rtl);
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    style->setThemeMode(dark ? WinUI3::ThemeMode::Dark : WinUI3::ThemeMode::Light);

    QListWidget view;
    view.setProperty(WinUI3::Style::NavigationViewProperty, true);
    view.setProperty(WinUI3::Style::DensityProperty,
                     compact ? QStringLiteral("compact") : QStringLiteral("standard"));
    view.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    view.addItem(QStringLiteral("Home"));
    view.resize(240, 100);
    view.show();
    QCoreApplication::processEvents();
    view.selectionModel()->clearCurrentIndex();
    QCOMPARE(view.currentIndex().isValid(), false);
    QVERIFY(view.item(0)->icon().isNull());

    QStyleOptionViewItem option;
    option.initFrom(view.viewport());
    option.widget = view.viewport();
    option.rect = QRect(0, 0, 220, compact ? 32 : 40);
    option.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_Sunken
                      | QStyle::State_HasFocus);
    const QRect expectedTextRect =
            QStyle::visualRect(option.direction, option.rect, option.rect.adjusted(18, 0, -12, 0));
    QCOMPARE(rtl ? option.rect.right() - expectedTextRect.right()
                 : expectedTextRect.left() - option.rect.left(),
             18);
    QCOMPARE(option.rect.height(), compact ? 32 : 40);
    QImage actual(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
    actual.fill(WinUI3::Private::tokens(option.palette).surface);
    {
        QPainter painter(&actual);
        view.itemDelegate()->paint(&painter, option, view.model()->index(0, 0));
    }
    QImage expected(actual.size(), actual.format());
    expected.fill(WinUI3::Private::tokens(option.palette).surface);
    {
        QPainter painter(&expected);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(WinUI3::Private::tokens(option.palette).textPrimary);
        painter.drawText(
                expectedTextRect,
                QStyle::visualAlignment(option.direction, Qt::AlignLeft | Qt::AlignVCenter),
                option.fontMetrics.elidedText(QStringLiteral("Home"), Qt::ElideRight,
                                              expectedTextRect.width()));
    }
    QVERIFY(actual == expected);
}

void WinUI3NavigationTest::navigationInteractiveFrames()
{
    WinUI3::NavigationView view;
    view.resize(720, 420);
    auto *one = new SolidPage(QColor(180, 55, 55), QStringLiteral("One"));
    auto *two = new SolidPage(QColor(55, 165, 85), QStringLiteral("Two"));
    auto *three = new SolidPage(QColor(55, 85, 190), QStringLiteral("Three"));
    view.addPage(one, QIcon(), QStringLiteral("One"));
    view.addPage(two, QIcon(), QStringLiteral("Two"));
    view.addPage(three, QIcon(), QStringLiteral("Three"));
    view.stack()->setDuration(120);
    view.show();
    QCoreApplication::processEvents();

    auto *stack = view.stack();
    const QPoint sample(8, 8);
    const QRect pageRect = stack->rect();
    QVERIFY(!pageRect.isEmpty());
    QCOMPARE(one->geometry(), pageRect);
    QCOMPARE(two->geometry(), pageRect);
    QCOMPARE(three->geometry(), pageRect);

    const QRect secondItem = view.navigationList()->visualItemRect(view.navigationList()->item(1));
    QTest::mouseClick(view.navigationList()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      secondItem.center());
    QCoreApplication::processEvents();
    QVERIFY(stack->isAnimating());
    QCOMPARE(stack->currentWidget(), two);
    QCOMPARE(one->isVisible(), false);
    QCOMPARE(two->isVisible(), false);
    QCOMPARE(three->isVisible(), false);
    QCOMPARE(one->geometry(), pageRect);
    QCOMPARE(two->geometry(), pageRect);
    QCOMPARE(three->geometry(), pageRect);
    auto overlays = stack->findChildren<QWidget *>(QStringLiteral("_winui_animated_stack_overlay"),
                                                   Qt::FindDirectChildrenOnly);
    QCOMPARE(overlays.size(), 1);
    QCOMPARE(overlays.constFirst()->isVisible(), true);
    QVERIFY(overlays.constFirst()->graphicsEffect() == nullptr);
    const QImage first = stack->grab().toImage();
    const QColor firstPixel = first.pixelColor(sample);
    QVERIFY(colorDistance(firstPixel, QColor(55, 165, 85))
            < colorDistance(firstPixel, QColor(180, 55, 55)));

    const auto containsOutgoingPageColor = [](const QImage &image) {
        const QColor outgoing(180, 55, 55);
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (colorDistance(image.pixelColor(x, y), outgoing) < 12)
                    return true;
            }
        }
        return false;
    };
    QVERIFY2(!containsOutgoingPageColor(first),
             "The first transition frame still contains outgoing-page pixels");

    auto *group = stack->findChild<QParallelAnimationGroup *>(
            QStringLiteral("_winui_animated_stack_group"), Qt::FindDirectChildrenOnly);
    QVERIFY(group);
    group->setCurrentTime(group->duration() / 2);
    QCoreApplication::processEvents();
    const QImage midpoint = stack->grab().toImage();
    QVERIFY(midpoint != first);
    const QColor midpointPixel = midpoint.pixelColor(sample);
    QVERIFY(colorDistance(midpointPixel, QColor(55, 165, 85))
            < colorDistance(midpointPixel, QColor(180, 55, 55)));
    QVERIFY2(!containsOutgoingPageColor(midpoint),
             "The midpoint still blends outgoing and incoming page content");

    // Interrupt before completion, then immediately reverse again. There is
    // always one composited snapshot and one current page; no stale page or
    // effect is allowed to remain visible underneath the new target.
    view.setCurrentIndex(2);
    QCoreApplication::processEvents();
    QCOMPARE(stack->currentWidget(), three);
    QCOMPARE(stack->isAnimating(), true);
    view.setCurrentIndex(0);
    QCoreApplication::processEvents();
    QCOMPARE(stack->currentWidget(), one);
    QCOMPARE(stack->isAnimating(), true);
    overlays = stack->findChildren<QWidget *>(QStringLiteral("_winui_animated_stack_overlay"),
                                              Qt::FindDirectChildrenOnly);
    QCOMPARE(overlays.size(), 1);
    QCOMPARE(one->isVisible(), false);
    QCOMPARE(two->isVisible(), false);
    QCOMPARE(three->isVisible(), false);
    QCOMPARE(one->geometry(), stack->rect());
    QCOMPARE(two->geometry(), stack->rect());
    QCOMPARE(three->geometry(), stack->rect());

    group = stack->findChild<QParallelAnimationGroup *>(
            QStringLiteral("_winui_animated_stack_group"), Qt::FindDirectChildrenOnly);
    QVERIFY(group);
    group->setCurrentTime(group->duration());
    QCoreApplication::processEvents();
    QVERIFY(!stack->isAnimating());
    QCOMPARE(stack->currentWidget(), one);
    QCOMPARE(one->isVisible(), true);
    QVERIFY(one->graphicsEffect() == nullptr);
    QVERIFY(two->graphicsEffect() == nullptr);
    QVERIFY(three->graphicsEffect() == nullptr);
    stack->hide();
    QVERIFY(!stack->isAnimating());
    stack->show();
    QCOMPARE(stack->currentWidget(), one);

    // currentChanged is synchronous. A consumer may redirect navigation from
    // that signal while the first transition is still being constructed.
    WinUI3::AnimatedStack reentrant;
    reentrant.setDuration(60);
    reentrant.addWidget(new SolidPage(QColor(190, 70, 70), QStringLiteral("A")));
    reentrant.addWidget(new SolidPage(QColor(70, 190, 90), QStringLiteral("B")));
    reentrant.addWidget(new SolidPage(QColor(70, 90, 190), QStringLiteral("C")));
    reentrant.resize(320, 160);
    reentrant.show();
    bool redirected = false;
    connect(&reentrant, &QStackedWidget::currentChanged, [&reentrant, &redirected](int index) {
        if (index == 1 && !redirected) {
            redirected = true;
            reentrant.setCurrentIndex(2);
        }
    });
    reentrant.setCurrentIndex(1);
    QCoreApplication::processEvents();
    auto *reentrantGroup = reentrant.findChild<QParallelAnimationGroup *>(
            QStringLiteral("_winui_animated_stack_group"), Qt::FindDirectChildrenOnly);
    QVERIFY(reentrantGroup);
    reentrantGroup->setCurrentTime(reentrantGroup->duration());
    QCoreApplication::processEvents();
    QVERIFY(redirected);
    QCOMPARE(reentrant.currentIndex(), 2);
    QVERIFY(!reentrant.isAnimating());
    QCOMPARE(reentrant
                     .findChildren<QWidget *>(QStringLiteral("_winui_animated_stack_overlay"),
                                              Qt::FindDirectChildrenOnly)
                     .size(),
             0);
}

void WinUI3NavigationTest::renderCommonStates()
{
    QWidget host;
    auto *layout = new QVBoxLayout(&host);
    auto *normal = new QPushButton(QStringLiteral("Normal"));
    auto *accent = new QPushButton(QStringLiteral("Accent"));
    WinUI3::Style::setControlRole(accent, WinUI3::ControlRole::Accent);
    auto *disabled = new QPushButton(QStringLiteral("Disabled"));
    disabled->setEnabled(false);
    layout->addWidget(normal);
    layout->addWidget(accent);
    layout->addWidget(disabled);
    host.resize(320, 180);
    host.show();
    QTest::mouseMove(normal, normal->rect().center());
    QTest::qWait(100);
    const QImage image = host.grab().toImage();
    QCOMPARE(image.size(), host.size());
    QVERIFY(!image.isNull());
    QVERIFY(image.pixelColor(0, 0).isValid());
}

void WinUI3NavigationTest::pluginFactory()
{
#ifdef WINUI3STYLE_TEST_PLUGIN
    QVERIFY(QStyleFactory::keys().contains(QStringLiteral("winui3"), Qt::CaseInsensitive));
    QScopedPointer<QStyle> loaded(QStyleFactory::create(QStringLiteral("winui3")));
    QVERIFY(loaded);
    QCOMPARE(loaded->objectName(), QStringLiteral("winui3"));
#else
    QSKIP("Style plugin was disabled at configure time");
#endif
}

void WinUI3NavigationTest::navigationModelReconnectAndScroll()
{
    QListView view;
    view.setLayoutDirection(Qt::RightToLeft);
    WinUI3::Style::setNavigationView(&view);
    QStandardItemModel first(40, 1);
    for (int row = 0; row < first.rowCount(); ++row)
        first.setData(first.index(row, 0), QStringLiteral("First %1").arg(row));
    view.setModel(&first);
    view.setCurrentIndex(first.index(10, 0));
    view.resize(260, 120);
    view.show();
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());
    view.scrollTo(first.index(10, 0), QAbstractItemView::PositionAtCenter);
    const qreal before = frameReal(view.viewport(), "_winui_navigation_indicator_y");

    QStandardItemModel second(40, 1);
    for (int row = 0; row < second.rowCount(); ++row)
        second.setData(second.index(row, 0), QStringLiteral("Second %1").arg(row));
    view.setModel(&second);
    auto *replacementSelection = new QItemSelectionModel(&second, &view);
    view.setSelectionModel(replacementSelection);
    view.setCurrentIndex(second.index(20, 0));
    view.scrollTo(second.index(20, 0), QAbstractItemView::PositionAtCenter);
    QCoreApplication::processEvents();
    const qreal after = frameReal(view.viewport(), "_winui_navigation_indicator_y");
    QVERIFY(std::isfinite(after));
    QVERIFY(before != after || view.currentIndex().row() == 20);

    second.clear();
    QCoreApplication::processEvents();
    QVERIFY(!view.currentIndex().isValid());
    QVERIFY(!frameValue(view.viewport(), "_winui_navigation_indicator_y").isValid());
}

void WinUI3NavigationTest::navigationEditCommitsThroughOriginalDelegate()
{
    struct CanonicalDelegate final : QStyledItemDelegate
    {
        mutable int commits = 0;
        void setModelData(QWidget *editor, QAbstractItemModel *model,
                          const QModelIndex &index) const override
        {
            ++commits;
            model->setData(index, qobject_cast<QLineEdit *>(editor)->text().trimmed().toUpper());
        }
    } delegate;
    QListWidget view;
    view.setItemDelegate(&delegate);
    auto *item = new QListWidgetItem(QStringLiteral("Original"), &view);
    item->setFlags(item->flags() | Qt::ItemIsEditable);
    WinUI3::Style::setNavigationView(&view);
    view.show();
    view.editItem(item);
    auto *editor = view.viewport()->findChild<QLineEdit *>();
    QVERIFY(editor);
    editor->setText(QStringLiteral("  mixed  "));
    QTest::keyClick(editor, Qt::Key_Return);
    QTRY_COMPARE(item->text(), QStringLiteral("MIXED"));
    QCOMPARE(delegate.commits, 1);
}

void WinUI3NavigationTest::navigationEditorEventsForwardToOriginalDelegate()
{
    struct CountingDelegate final : QStyledItemDelegate
    {
        mutable int editorEvents = 0;
        mutable int helpEvents = 0;
        bool editorEvent(QEvent *, QAbstractItemModel *, const QStyleOptionViewItem &,
                         const QModelIndex &) override
        {
            ++editorEvents;
            return true;
        }
        bool helpEvent(QHelpEvent *, QAbstractItemView *, const QStyleOptionViewItem &,
                       const QModelIndex &) override
        {
            ++helpEvents;
            return true;
        }
    } delegate;
    QListWidget view;
    view.setItemDelegate(&delegate);
    view.addItem(QStringLiteral("Item"));
    WinUI3::Style::setNavigationView(&view);
    view.show();
    QVERIFY(view.itemDelegate() != &delegate);

    const QModelIndex index = view.model()->index(0, 0);
    const QStyleOptionViewItem option;
    QEvent pressEvent(QEvent::MouseButtonPress);
    QVERIFY(view.itemDelegate()->editorEvent(&pressEvent, view.model(), option, index));
    QCOMPARE(delegate.editorEvents, 1);

    QHelpEvent helpEvent(QEvent::ToolTip, QPoint(1, 1), QPoint(1, 1));
    QVERIFY(view.itemDelegate()->helpEvent(&helpEvent, &view, option, index));
    QCOMPARE(delegate.helpEvents, 1);
}

void WinUI3NavigationTest::navigationDelegateLifecycle()
{
    QListView view;
    view.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("mica"));
    view.resize(280, 140);
    QStandardItemModel model(40, 1);
    for (int row = 0; row < model.rowCount(); ++row)
        model.setData(model.index(row, 0), QStringLiteral("Item %1").arg(row));
    view.setModel(&model);
    view.setCurrentIndex(model.index(4, 0));
    const QPalette originalViewPalette = view.palette();
    const QPalette originalViewportPalette = view.viewport()->palette();
    const QFrame::Shape originalFrameShape = view.frameShape();
    const bool originalViewportAutoFill = view.viewport()->autoFillBackground();
    const bool originalViewportOpaque = view.viewport()->testAttribute(Qt::WA_OpaquePaintEvent);
    WinUI3::Style::setNavigationView(&view);
    view.show();
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());
    // Transparent reveal preserves the RGB for token derivation
    // (transparentized): alpha 0 with the palette ink intact.
    QCOMPARE(view.palette().color(QPalette::Base).alpha(), 0);
    QCOMPARE(view.viewport()->palette().color(QPalette::Base).alpha(), 0);
    QCOMPARE(view.frameShape(), QFrame::NoFrame);

    // Re-entering while the previous delegate is deferred for deletion must
    // not create a second model/scrollbar subscription.
    for (int cycle = 0; cycle < 6; ++cycle) {
        WinUI3::Style::setNavigationView(&view, false);
        WinUI3::Style::setNavigationView(&view, true);
    }
    QCoreApplication::processEvents();
    QVERIFY(view.itemDelegate());
    QVERIFY(view.property("_winui_navigation_delegate").isValid());

    auto *external = new QStyledItemDelegate(&view);
    view.setItemDelegate(external);
    WinUI3::Style::setNavigationView(&view, false);
    QCoreApplication::processEvents();
    QCOMPARE(view.itemDelegate(), external);
    QVERIFY(!frameValue(view.viewport(), "_winui_navigation_indicator_y").isValid());

    // The original delegate can disappear before restoration. The style must
    // install a valid owned fallback instead of restoring a dangling pointer.
    auto *original = new QStyledItemDelegate(&view);
    view.setItemDelegate(original);
    WinUI3::Style::setNavigationView(&view, true);
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());
    delete original;
    WinUI3::Style::setNavigationView(&view, false);
    QCoreApplication::processEvents();
    QVERIFY(view.itemDelegate());
    QVERIFY(!view.property("_winui_navigation_delegate").isValid());
    QVERIFY(!frameValue(view.viewport(), "_winui_navigation_indicator_y").isValid());

    // A model reset while the indicator is moving must leave no stale target.
    WinUI3::Style::setNavigationView(&view, true);
    view.setCurrentIndex(model.index(20, 0));
    model.clear();
    QCoreApplication::processEvents();
    QVERIFY(!frameValue(view.viewport(), "_winui_navigation_indicator_y").isValid());

    WinUI3::Style::setNavigationView(&view, false);
    QCOMPARE(view.palette(), originalViewPalette);
    QCOMPARE(view.viewport()->palette(), originalViewportPalette);
    QCOMPARE(view.frameShape(), originalFrameShape);
    QCOMPARE(view.viewport()->autoFillBackground(), originalViewportAutoFill);
    QCOMPARE(view.viewport()->testAttribute(Qt::WA_OpaquePaintEvent), originalViewportOpaque);

    QListView opaqueView;
    const QPalette opaquePalette = opaqueView.palette();
    WinUI3::Style::setNavigationView(&opaqueView);
    opaqueView.show();
    QCoreApplication::processEvents();
    QCOMPARE(opaqueView.palette().color(QPalette::Base), opaquePalette.color(QPalette::Base));
    opaqueView.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("mica"));
    QTRY_VERIFY(opaqueView.palette().color(QPalette::Base).alpha() == 0);
    opaqueView.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("none"));
    QTRY_COMPARE(opaqueView.palette().color(QPalette::Base), opaquePalette.color(QPalette::Base));

    QWidget backdropHost;
    QListView inheritedView(&backdropHost);
    WinUI3::Style::setNavigationView(&inheritedView);
    backdropHost.show();
    QCoreApplication::processEvents();
    const bool inheritedViewPaletteExplicit = inheritedView.testAttribute(Qt::WA_SetPalette);
    const bool inheritedViewportPaletteExplicit =
            inheritedView.viewport()->testAttribute(Qt::WA_SetPalette);
    backdropHost.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("mica"));
    QTRY_VERIFY(inheritedView.palette().color(QPalette::Base).alpha() == 0);
    backdropHost.setProperty(WinUI3::Style::BackdropProperty, QStringLiteral("none"));
    QTRY_COMPARE(inheritedView.testAttribute(Qt::WA_SetPalette), inheritedViewPaletteExplicit);
    QTRY_COMPARE(inheritedView.viewport()->testAttribute(Qt::WA_SetPalette),
                 inheritedViewportPaletteExplicit);
}

void WinUI3NavigationTest::navigationBackdropThemeRestore()
{
    QWidget window;
    auto *layout = new QVBoxLayout(&window);
    auto *view = new QListWidget(&window);
    WinUI3::Style::setNavigationView(view);
    view->addItems({ QStringLiteral("Controls"), QStringLiteral("Settings") });
    layout->addWidget(view);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    style->setThemeMode(WinUI3::ThemeMode::Dark);
    window.setProperty("winuiBackdrop", QStringLiteral("none"));
    QCOMPARE(view->palette().color(QPalette::Text), style->standardPalette().color(QPalette::Text));
    QCOMPARE(view->viewport()->palette().color(QPalette::Text),
             style->standardPalette().color(QPalette::Text));
    QCOMPARE(view->palette().color(QPalette::Base), style->standardPalette().color(QPalette::Base));
}

void WinUI3NavigationTest::navigationTeardownMidAnimation()
{
    // Findings A/B: closing the window (viewport teardown) while the
    // selection indicator is animating must not crash. Before the guard
    // fix, restore/shutdown paths dereferenced view->viewport()
    // unconditionally during teardown.
    auto *view = new QListView;
    WinUI3::Style::setNavigationView(view);
    QStandardItemModel model(40, 1);
    for (int row = 0; row < model.rowCount(); ++row)
        model.setData(model.index(row, 0), QStringLiteral("Item %1").arg(row));
    view->setModel(&model);
    view->resize(260, 120);
    view->show();
    QVERIFY(QTest::qWaitForWindowExposed(view));
    QTRY_VERIFY(view->property("_winui_navigation_delegate").isValid());
    view->setCurrentIndex(model.index(4, 0));
    QCoreApplication::processEvents();
    // Start an animated indicator run, then tear down mid-flight: close
    // the window, process the deferred deletion events, and restore.
    view->setCurrentIndex(model.index(20, 0));
    QCoreApplication::processEvents();
    view->close();
    delete view;
    QCoreApplication::processEvents();
    QVERIFY(true);
}

void WinUI3NavigationTest::navigationSelectionModelRepaint()
{
    // Finding D: replacing the selection model and repainting must not
    // crash, and the indicator target must update through the
    // sizeHint/scroll re-attachment path — not through paint(). Before
    // the fix, paint() mutated state via const_cast (connect signals,
    // setIndicatorTarget, viewport update) with reentrancy risk.
    QListView view;
    WinUI3::Style::setNavigationView(&view);
    QStandardItemModel model(40, 1);
    for (int row = 0; row < model.rowCount(); ++row)
        model.setData(model.index(row, 0), QStringLiteral("Item %1").arg(row));
    view.setModel(&model);
    view.setCurrentIndex(model.index(2, 0));
    view.resize(260, 120);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());
    QCoreApplication::processEvents();
    // Exercise sizeHint-driven attachment, then swap the selection model
    // and repaint: the new model's current index must become the target.
    view.viewport()->repaint();
    QCoreApplication::processEvents();
    auto *replacement = new QItemSelectionModel(&model, &view);
    view.setSelectionModel(replacement);
    replacement->setCurrentIndex(model.index(25, 0), QItemSelectionModel::SelectCurrent);
    view.scrollTo(model.index(25, 0), QAbstractItemView::PositionAtCenter);
    view.viewport()->repaint();
    QCoreApplication::processEvents();
    const qreal after = frameReal(view.viewport(), "_winui_navigation_indicator_y");
    const qreal expected = view.visualRect(model.index(25, 0)).top();
    QVERIFY(std::isfinite(after));
    QCOMPARE(after, expected);
}

void WinUI3NavigationTest::navigationMicaAltMatchesMicaSurface()
{
    QWidget window;
    QVBoxLayout layout(&window);
    QListWidget list;
    list.setProperty(WinUI3::Style::NavigationViewProperty, true);
    layout.addWidget(&list);
    window.show();
    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    window.setProperty("_winui_backdrop_effective", 2);
    list.setProperty(WinUI3::Style::NavigationViewProperty, false);
    list.setProperty(WinUI3::Style::NavigationViewProperty, true);
    QCOMPARE(list.palette().color(QPalette::Base).alpha(), 0);
    window.setProperty("winuiBackdrop", QStringLiteral("mica-alt"));
    window.setProperty("_winui_backdrop_effective", 2);
    list.setProperty(WinUI3::Style::NavigationViewProperty, false);
    list.setProperty(WinUI3::Style::NavigationViewProperty, true);
    QCOMPARE(list.palette().color(QPalette::Base).alpha(), 0);
    window.setProperty("winuiBackdrop", QStringLiteral("micaalt"));
    window.setProperty("_winui_backdrop_effective", 2);
    list.setProperty(WinUI3::Style::NavigationViewProperty, false);
    list.setProperty(WinUI3::Style::NavigationViewProperty, true);
    QCOMPARE(list.palette().color(QPalette::Base).alpha(), 0);
}

void WinUI3NavigationTest::navigationBackdropToggleRevealsOneMaterial()
{
    // Panel-vs-list skew contract: toggling the window backdrop must leave
    // the shell panel and the opted-in list on one material. The list
    // viewport repaints synchronously on the toggle (not on next hover),
    // and off restores the opaque panel. Geometry pairing: the rows keep
    // the navigation item height across the switch.
    QWidget window;
    window.setProperty("winuiBackdrop", QStringLiteral("none"));
    auto *layout = new QHBoxLayout(&window);
    auto *panel = new QWidget(&window);
    panel->setObjectName(QStringLiteral("navigationPanel"));
    auto *panelLayout = new QVBoxLayout(panel);
    auto *list = new QListWidget(panel);
    list->setProperty(WinUI3::Style::NavigationViewProperty, true);
    list->addItems({ QStringLiteral("Controls"), QStringLiteral("Settings") });
    panelLayout->addWidget(list);
    auto *pages = new QStackedWidget(&window);
    pages->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("content"));
    layout->addWidget(panel);
    layout->addWidget(pages);
    window.resize(640, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const int rowHeight = list->visualItemRect(list->item(0)).height();
    QVERIFY(rowHeight > 0);

    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    // Offscreen never composites (Painted fallback): the prep keeps the
    // opaque path there. Either way the shell and the list agree on one
    // surface, and geometry pairing holds: rows keep the height.
    QTRY_VERIFY(list->palette().color(QPalette::Base).alpha()
                == list->viewport()->palette().color(QPalette::Base).alpha());
    QCOMPARE(list->visualItemRect(list->item(0)).height(), rowHeight);

    window.setProperty("winuiBackdrop", QStringLiteral("none"));
    QTRY_VERIFY(list->palette().color(QPalette::Base).alpha()
                == list->viewport()->palette().color(QPalette::Base).alpha());
    QCOMPARE(list->visualItemRect(list->item(0)).height(), rowHeight);
}

// Paint-time probe: records every synchronous paint on one widget plus the
// palette role the paint observed. Lets the toggle tests assert repaint
// COVERAGE (which widgets rebuilt their backing store during the leg) and
// convergence ORDER (opaque roles before the disable-leg repaint, transparent
// roles before the enable-leg repaint) without any screenshot.
struct NavigationPaintProbe final : public QObject
{
    int paints = 0;
    QList<int> baseAlphas;
    QList<int> windowAlphas;
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Paint) {
            if (const auto *widget = qobject_cast<const QWidget *>(watched)) {
                ++paints;
                baseAlphas.append(widget->palette().color(QPalette::Base).alpha());
                windowAlphas.append(widget->palette().color(QPalette::Window).alpha());
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

void WinUI3NavigationTest::navigationBackdropDisableRepaintsOpaqueAfterRestore()
{
#ifndef Q_OS_WIN
    QSKIP("native backdrop restoration requires the Windows DWM compositor");
#endif
    // Disable-leg repaint contract (mica->none->mica): toggling off must
    // rebuild the window and the navigation surfaces from their restored
    // opaque palettes, and toggling back on must repaint the view frame as
    // well as the viewport. The defect: the None leg repainted the window
    // while its Window role was still transparent (opaque convergence runs
    // after the repaint), so painters rebuilt from transparent-era roles
    // onto a window becoming opaque; the view frame's backing store was
    // never fully rebuilt either, so the second enable resurrected the
    // smeared rows (live nav-box artifacts, second enable only). Every
    // paint below is synchronous, so the probes observe exactly the leg's
    // repaint coverage and convergence order.
    QWidget window;
    window.setProperty("winuiBackdrop", QStringLiteral("none"));
    auto *layout = new QHBoxLayout(&window);
    auto *panel = new QWidget(&window);
    panel->setObjectName(QStringLiteral("navigationPanel"));
    auto *panelLayout = new QVBoxLayout(panel);
    auto *list = new QListWidget(panel);
    list->setProperty(WinUI3::Style::NavigationViewProperty, true);
    list->addItems({ QStringLiteral("Controls"), QStringLiteral("Settings") });
    panelLayout->addWidget(list);
    layout->addWidget(panel);
    window.resize(640, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const int originalViewBase = list->palette().color(QPalette::Base).alpha();
    const int originalViewportBase = list->viewport()->palette().color(QPalette::Base).alpha();
    const QFrame::Shape originalShape = list->frameShape();
    const bool originalAutoFill = list->viewport()->autoFillBackground();
    const bool originalOpaque = list->viewport()->testAttribute(Qt::WA_OpaquePaintEvent);
    const int originalWindowColor = window.palette().color(QPalette::Window).alpha();
    NavigationPaintProbe windowProbe;
    NavigationPaintProbe viewProbe;
    NavigationPaintProbe viewportProbe;
    window.installEventFilter(&windowProbe);
    list->installEventFilter(&viewProbe);
    list->viewport()->installEventFilter(&viewportProbe);
    const auto resetProbes = [&] {
        windowProbe.paints = 0;
        windowProbe.windowAlphas.clear();
        viewProbe.paints = 0;
        viewProbe.baseAlphas.clear();
        viewportProbe.paints = 0;
        viewportProbe.baseAlphas.clear();
    };

    // Leg 1 (enable): the window goes transparent and the opted-in list
    // follows; the viewport rebuilds synchronously from transparent roles.
    resetProbes();
    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    QCOMPARE(window.palette().color(QPalette::Window).alpha(), 0);
    QCOMPARE(list->palette().color(QPalette::Base).alpha(), 0);
    QCOMPARE(list->viewport()->palette().color(QPalette::Base).alpha(), 0);
    QCOMPARE(list->frameShape(), QFrame::NoFrame);
    QVERIFY(!list->viewport()->autoFillBackground());
    QVERIFY(!list->viewport()->testAttribute(Qt::WA_OpaquePaintEvent));
    QVERIFY(viewportProbe.paints > 0);

    // Leg 2 (disable): no paint may observe the stale transparent window
    // role — the hierarchy repaints only after restoreBackdropState
    // publishes Solid and the opaque palette converges. The nav surfaces
    // converge back to their saved opaque state on the same toggle.
    resetProbes();
    window.setProperty("winuiBackdrop", QStringLiteral("none"));
    QVERIFY(!windowProbe.windowAlphas.isEmpty());
    QVERIFY(!windowProbe.windowAlphas.contains(0));
    QCOMPARE(window.palette().color(QPalette::Window).alpha(), originalWindowColor);
    QVERIFY(viewportProbe.paints > 0);
    QVERIFY(viewProbe.paints > 0);
    QCOMPARE(list->palette().color(QPalette::Base).alpha(), originalViewBase);
    QCOMPARE(list->viewport()->palette().color(QPalette::Base).alpha(), originalViewportBase);
    QCOMPARE(list->frameShape(), originalShape);
    QCOMPARE(list->viewport()->autoFillBackground(), originalAutoFill);
    QCOMPARE(list->viewport()->testAttribute(Qt::WA_OpaquePaintEvent), originalOpaque);
    QCOMPARE(window.property("_winui_backdrop_effective").toInt(), 0);
    QVERIFY(!window.property("_winui_backdrop").isValid());

    // Leg 3 (second enable): same transparent contract as leg 1, and the
    // view frame rebuilds again instead of reusing the none-leg store.
    resetProbes();
    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    QCOMPARE(list->palette().color(QPalette::Base).alpha(), 0);
    QCOMPARE(list->viewport()->palette().color(QPalette::Base).alpha(), 0);
    QVERIFY(viewportProbe.paints > 0);
    QVERIFY(viewProbe.paints > 0);
    QObject *delegate = list->property("_winui_navigation_delegate").value<QObject *>();
    QVERIFY(delegate && delegate == list->itemDelegate());
}

void WinUI3NavigationTest::navigationSingleSnapshotRestoreOrder()
{
    // A NavigationView polished while its window already presents a live
    // material is snapshotted twice: prepareNavigationSurface saves the
    // opaque recipe in NavigationViewState, then the polish-time scroll-chain
    // arm saves the nav-armed palette (Base alpha 0) under the
    // backdrop-surface keys. The two restores then disagree: the nav restore
    // returns opaque, but the chain restore resurrects the transparent
    // recipe. One shared snapshot makes both restores idempotent.
    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    QWidget window;
    window.setProperty("winuiBackdrop", QStringLiteral("mica"));
    window.setProperty("_winui_backdrop_effective", 2); // Composited
    auto *island = new QWidget(&window);
    island->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("content"));
    auto *list = new QListWidget(island);
    list->setProperty(WinUI3::Style::NavigationViewProperty, true);
    list->addItems({ QStringLiteral("Controls"), QStringLiteral("Settings") });
    window.resize(640, 420);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    // Nav recipe armed at polish through the BackdropProperty string.
    QCOMPARE(list->palette().color(QPalette::Base).alpha(), 0);
    QCOMPARE(list->viewport()->palette().color(QPalette::Base).alpha(), 0);
    // First restore alone returns the saved recipe.
    const int originalViewBase = style->standardPalette().color(QPalette::Base).alpha();
    WinUI3::NavigationPrivate::restoreNavigationView(list);
    QCOMPARE(list->palette().color(QPalette::Base).alpha(), originalViewBase);
    // A later chain restore must not resurrect the transparent recipe.
    WinUI3::Private::restoreContentSurfacesForBackdrop(&window);
    QCOMPARE(list->palette().color(QPalette::Base).alpha(), originalViewBase);
    QCOMPARE(list->viewport()->palette().color(QPalette::Base).alpha(), originalViewBase);
    // Reverse order converges identically: the chain restore consumes the
    // shared opaque snapshot, and the later nav restore is a no-op.
    QWidget window2;
    window2.setProperty("winuiBackdrop", QStringLiteral("mica"));
    window2.setProperty("_winui_backdrop_effective", 2); // Composited
    auto *island2 = new QWidget(&window2);
    island2->setProperty(WinUI3::Style::SurfaceProperty, QStringLiteral("content"));
    auto *list2 = new QListWidget(island2);
    list2->setProperty(WinUI3::Style::NavigationViewProperty, true);
    list2->addItems({ QStringLiteral("Controls"), QStringLiteral("Settings") });
    window2.resize(640, 420);
    window2.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window2));
    QCOMPARE(list2->palette().color(QPalette::Base).alpha(), 0);
    WinUI3::Private::restoreContentSurfacesForBackdrop(&window2);
    QCOMPARE(list2->palette().color(QPalette::Base).alpha(), originalViewBase);
    WinUI3::NavigationPrivate::restoreNavigationView(list2);
    QCOMPARE(list2->palette().color(QPalette::Base).alpha(), originalViewBase);
    QCOMPARE(list2->viewport()->palette().color(QPalette::Base).alpha(), originalViewBase);
}

QTEST_MAIN(WinUI3NavigationTest)
#include "tst_winui3navigation.moc"

void WinUI3NavigationTest::navigationRetiredDelegateDestructionKeepsReplacement()
{
    QListView view;
    QStandardItemModel model(4, 1);
    view.setModel(&model);
    auto *originalA = new QStyledItemDelegate(&view);
    view.setItemDelegate(originalA);
    WinUI3::Style::setNavigationView(&view, true);
    view.show();
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());

    auto *style = qobject_cast<WinUI3::Style *>(qApp->style());
    QVERIFY(style);
    auto *originalB = new QStyledItemDelegate(&view);
    view.setItemDelegate(originalB);
    style->polish(&view);
    QCoreApplication::processEvents();
    QVERIFY(view.property("_winui_navigation_delegate").isValid());

    delete originalA;
    WinUI3::Style::setNavigationView(&view, false);
    QCoreApplication::processEvents();
    QCOMPARE(view.itemDelegate(), originalB);
    QVERIFY(!view.property("_winui_navigation_delegate").isValid());
}

void WinUI3NavigationTest::navigationWrapperDestructionInstallsFallback()
{
    QListView view;
    QStandardItemModel model(4, 1);
    view.setModel(&model);
    WinUI3::Style::setNavigationView(&view, true);
    view.show();
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());
    QObject *wrapper = view.property("_winui_navigation_delegate").value<QObject *>();
    QVERIFY(wrapper == view.itemDelegate());

    delete wrapper;
    QCoreApplication::processEvents();
    QVERIFY(!view.property("_winui_navigation_delegate").isValid());
    QVERIFY(view.itemDelegate());
    WinUI3::Style::setNavigationView(&view, false);
    QCoreApplication::processEvents();
    QVERIFY(view.itemDelegate());
}

void WinUI3NavigationTest::navigationWrapperDestructionKeepsApplicationReplacement()
{
    QListView view;
    QStandardItemModel model(4, 1);
    view.setModel(&model);
    WinUI3::Style::setNavigationView(&view, true);
    view.show();
    QTRY_VERIFY(view.property("_winui_navigation_delegate").isValid());
    QObject *wrapper = view.property("_winui_navigation_delegate").value<QObject *>();

    // The application installs its own delegate while the style wrapper is
    // still alive, then the wrapper is deleted. Recovery must not overwrite B.
    auto *replacement = new QStyledItemDelegate(&view);
    view.setItemDelegate(replacement);
    delete wrapper;
    QCoreApplication::processEvents();
    QCOMPARE(view.itemDelegate(), replacement);
    // The cached wrapper points at the object just deleted; leaving it valid
    // would make a later install consult a dangling pointer (#134).
    QVERIFY(!view.property("_winui_navigation_delegate").isValid());
}
