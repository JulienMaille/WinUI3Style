// SPDX-License-Identifier: LGPL-2.1-or-later
// ComboBox press/release lifetime: interaction state must not outlive the
// widget or leak into a replacement at a reused address. Split from
// tst_winui3combobox.cpp per the 60 KB per-binary ratchet.
#include <winui3style/winui3style.h>

#include <QComboBox>
#include <QTest>

#include <new>

#include "winui3testhelpers.h"

class WinUI3ComboBoxLifetimeTest final : public QObject, private WinUI3StandardTestFixture
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void quickComboReleaseKeepsHoverAnimation();
    void destroyedPressedComboDoesNotAffectReplacement();
};

void WinUI3ComboBoxLifetimeTest::initTestCase()
{
    initializeStandardWinUI3TestStyle();
}

void WinUI3ComboBoxLifetimeTest::init()
{
    resetStandardWinUI3TestStyle();
}

void WinUI3ComboBoxLifetimeTest::cleanup()
{
    cleanupStandardWinUI3TestWidgets();
}

void WinUI3ComboBoxLifetimeTest::quickComboReleaseKeepsHoverAnimation()
{
    QComboBox combo;
    combo.addItems({ QStringLiteral("One"), QStringLiteral("Two") });
    combo.resize(180, 32);
    combo.show();
    QTRY_VERIFY(combo.isVisible());
    QEnterEvent enter(combo.rect().center(), combo.rect().center(),
                      combo.mapToGlobal(combo.rect().center()));
    QCoreApplication::sendEvent(&combo, &enter);
    QTRY_VERIFY_WITH_TIMEOUT(frameReal(&combo, "_winui_hover_progress") > 0.0, 100);
    QVERIFY(frameReal(&combo, "_winui_hover_progress") < 1.0);
    QTest::mousePress(&combo, Qt::LeftButton, Qt::NoModifier, combo.rect().center());
    // Release outside: cancels the popup, so no leave event can stop hover.
    QTest::mouseRelease(&combo, Qt::LeftButton, Qt::NoModifier, QPoint(-5, -5));
    QTRY_VERIFY_WITH_TIMEOUT(frameReal(&combo, "_winui_hover_progress") > 0.99, 500);
}

void WinUI3ComboBoxLifetimeTest::destroyedPressedComboDoesNotAffectReplacement()
{
    alignas(QComboBox) unsigned char storage[sizeof(QComboBox)];
    auto *first = new (storage) QComboBox;
    first->addItems({ QStringLiteral("One"), QStringLiteral("Two") });
    first->show();
    QTest::mousePress(first, Qt::LeftButton, Qt::NoModifier, first->rect().center());
    first->~QComboBox();
    auto *replacement = new (storage) QComboBox;
    replacement->addItems({ QStringLiteral("One"), QStringLiteral("Two") });
    replacement->show();
    QTest::mouseRelease(replacement, Qt::LeftButton, Qt::NoModifier, replacement->rect().center());
    const bool popupVisible = replacement->view()->window()->isVisible();
    replacement->hidePopup();
    replacement->~QComboBox();
    QVERIFY(!popupVisible);
}

QTEST_MAIN(WinUI3ComboBoxLifetimeTest)
#include "tst_winui3comboboxlifetime.moc"
