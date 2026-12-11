// SPDX-License-Identifier: LGPL-2.1-or-later
// Designer example contracts: every examples/designer-ui/*.ui is one stock
// widget carrying one winui* dynamic property (no promoted custom widgets,
// no stylesheets), loaded here through QUiLoader so the examples cannot rot.
#include <winui3style/winui3style.h>

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFrame>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QUiLoader>
#include <QWidget>

#include "winui3testhelpers.h"

class WinUI3ExamplesTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void settingsCardExampleLoads();
    void settingsExpanderExampleLoads();
    void toggleSwitchExampleLoads();
    void accentButtonExampleLoads();
    void navigationViewExampleLoads();
    void verticalSpinBoxExampleLoads();
    void contentDialogExampleLoads();
    void backdropExampleLoads();
    void compactDensityExampleLoads();
    void examplesArePlainStockWidgets();
};

void WinUI3ExamplesTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3ExamplesTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3ExamplesTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

namespace {
QString examplePath(const char *fileName)
{
    return QStringLiteral(WINUI3STYLE_EXAMPLES_DIR) + QLatin1Char('/') + QLatin1String(fileName);
}

QWidget *loadExample(const char *fileName)
{
    QUiLoader loader;
    QFile file(examplePath(fileName));
    if (!file.open(QIODevice::ReadOnly))
        return nullptr;
    return loader.load(&file);
}

template <typename T>
T *loadAs(const char *fileName, const char *objectName)
{
    QWidget *top = loadExample(fileName);
    if (!top)
        return nullptr;
    T *widget = top->findChild<T *>(QLatin1String(objectName));
    // Detach so cleanupStandardWinUI3TestWidgets() can delete the tree.
    top->setParent(nullptr);
    return widget;
}
} // namespace

void WinUI3ExamplesTest::settingsCardExampleLoads()
{
    auto *card = loadAs<QFrame>("settings-card.ui", "notificationsCard");
    QVERIFY(card);
    QCOMPARE(card->property("winuiSettingsCard").toBool(), true);
    QVERIFY(card->layout());
}

void WinUI3ExamplesTest::settingsExpanderExampleLoads()
{
    QWidget *top = loadExample("settings-expander.ui");
    QVERIFY(top);
    auto *card = top->findChild<QFrame *>(QStringLiteral("advancedCard"));
    QVERIFY(card);
    auto *details = top->findChild<QWidget *>(QStringLiteral("detailsHost"));
    QVERIFY(details);
    QCOMPARE(card->property("winuiSettingsCard").toBool(), true);
    QCOMPARE(card->property("winuiSettingsCardExpanded").toBool(), false);
    QCOMPARE(details->property("winuiSettingsCardExpansion").toBool(), true);
    // The style finds the collapsible content as a direct child of the card.
    QCOMPARE(details->parentWidget(), card);
    top->setParent(nullptr);
}

void WinUI3ExamplesTest::toggleSwitchExampleLoads()
{
    auto *toggle = loadAs<QCheckBox>("toggle-switch.ui", "notificationsToggle");
    QVERIFY(toggle);
    QCOMPARE(toggle->property("winuiToggleSwitch").toBool(), true);
    QCOMPARE(toggle->property("winuiOnText").toString(), QStringLiteral("On"));
    QCOMPARE(toggle->property("winuiOffText").toString(), QStringLiteral("Off"));
    QVERIFY(toggle->isChecked());
    QVERIFY(WinUI3::Style::isToggleSwitch(toggle));
}

void WinUI3ExamplesTest::accentButtonExampleLoads()
{
    auto *button = loadAs<QPushButton>("accent-button.ui", "accentButton");
    QVERIFY(button);
    QCOMPARE(button->property("winuiControlRole").toString(), QStringLiteral("accent"));
}

void WinUI3ExamplesTest::navigationViewExampleLoads()
{
    auto *view = loadAs<QListWidget>("navigation-view.ui", "navigationList");
    QVERIFY(view);
    QCOMPARE(view->property("winuiNavigationView").toBool(), true);
    QCOMPARE(view->count(), 3);
}

void WinUI3ExamplesTest::verticalSpinBoxExampleLoads()
{
    auto *spin = loadAs<QSpinBox>("vertical-spin-box.ui", "verticalSpinBox");
    QVERIFY(spin);
    QCOMPARE(spin->property("winuiVerticalSpinButtons").toBool(), true);
    QCOMPARE(spin->value(), 42);
    QVERIFY(WinUI3::Style::hasVerticalSpinButtons(spin));
}

void WinUI3ExamplesTest::contentDialogExampleLoads()
{
    QWidget *top = loadExample("content-dialog.ui");
    QVERIFY(top);
    QVERIFY(qobject_cast<QDialog *>(top));
    QCOMPARE(top->property("winuiContentDialog").toBool(), true);
    QVERIFY(top->findChild<QDialogButtonBox *>(QStringLiteral("buttonBox")));
    top->setParent(nullptr);
}

void WinUI3ExamplesTest::backdropExampleLoads()
{
    QWidget *top = loadExample("backdrop.ui");
    QVERIFY(top);
    QCOMPARE(top->property("winuiBackdrop").toString(), QStringLiteral("mica"));
    top->setParent(nullptr);
}

void WinUI3ExamplesTest::compactDensityExampleLoads()
{
    QWidget *top = loadExample("compact-density.ui");
    QVERIFY(top);
    QCOMPARE(top->property("winuiDensity").toString(), QStringLiteral("compact"));
    QCOMPARE(WinUI3::Style::densityMode(top), WinUI3::DensityMode::Compact);
    top->setParent(nullptr);
}

void WinUI3ExamplesTest::examplesArePlainStockWidgets()
{
    const char *files[] = { "settings-card.ui",  "settings-expander.ui", "toggle-switch.ui",
                            "accent-button.ui",  "navigation-view.ui",   "vertical-spin-box.ui",
                            "content-dialog.ui", "backdrop.ui",          "compact-density.ui" };
    for (const char *fileName : files) {
        QFile file(examplePath(fileName));
        QVERIFY2(file.open(QIODevice::ReadOnly), fileName);
        const QString text = QString::fromUtf8(file.readAll());
        QVERIFY2(!text.contains(QLatin1String("<customwidgets>")), fileName);
        QVERIFY2(!text.contains(QLatin1String("styleSheet")), fileName);
        QVERIFY2(!text.contains(QLatin1String("setStyleSheet")), fileName);
    }
}

QTEST_MAIN(WinUI3ExamplesTest)
#include "tst_winui3examples.moc"
