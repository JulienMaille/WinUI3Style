// SPDX-License-Identifier: LGPL-2.1-or-later
#include <winui3style/settingscard.h>
#include <winui3style/winui3icons.h>
#include <winui3style/winui3style.h>

#include "winui3tokens_p.h"
#include "winui3settingscardmotion_p.h"
#include "winui3paint_p.h"
#include "winui3qtcompat_p.h"
#include "winui3typography_p.h"

#include <QGridLayout>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QShowEvent>
#include <QVariantAnimation>
#include <QVBoxLayout>

namespace WinUI3 {

namespace {

} // namespace

SettingsCard::SettingsCard(QWidget *parent)
    : QFrame(parent),
      m_headerLayout(new QGridLayout),
      m_rootLayout(new QVBoxLayout(this)),
      m_headerHost(new QWidget(this)),
      m_iconLabel(new QLabel(this)),
      m_titleLabel(new QLabel(this)),
      m_descriptionLabel(new QLabel(this)),
      m_chevronLabel(new QLabel(this)),
      m_expandableHost(new QWidget(this)),
      m_expansionAnimation(new QVariantAnimation(this))
{
    Style::setSettingsCard(this);
    // Card-interactivity (focus/cursor) is owned by updateInteractivity():
    // only cards with an expandable widget are card-interactive.
    setMouseTracking(true);
    // A SettingsCard owns its vertical rhythm.  QSizePolicy::Minimum carries
    // GrowFlag, so Designer layouts used to distribute every spare pixel
    // between collapsed cards and turn the standard 85 px rows into tall
    // panels.  Fixed still follows sizeHint()/updateGeometry() while the
    // expandable content animates, but leaves spare page height to the
    // layout's trailing stretch.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAttribute(Qt::WA_Hover);

    setContentsMargins(0, 0, 0, 0);
    m_rootLayout->setContentsMargins(0, 0, 0, 0);
    m_rootLayout->setSpacing(0);
    // The style paints the card and its expansion separator.
    m_expandableHost->setAutoFillBackground(false);
    m_headerHost->setObjectName(QStringLiteral("_winui_settings_card_headerHost"));
    m_expandableHost->setObjectName(QStringLiteral("_winui_settings_card_expandableHost"));
    m_headerHost->setMouseTracking(true);
    m_headerHost->installEventFilter(this);
    m_headerHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_headerLayout->setContentsMargins(
            Private::SettingsCardPadding + Private::SettingsCardBorderThickness, 12,
            Private::SettingsCardPadding + Private::SettingsCardBorderThickness, 12);
    m_headerLayout->setHorizontalSpacing(Private::SettingsCardIconTrailingMargin);
    m_headerLayout->setVerticalSpacing(2);
    m_iconLabel->setFixedWidth(20 + Private::SettingsCardIconLeadingMargin);
    m_iconLabel->setContentsMargins(Private::SettingsCardIconLeadingMargin, 0, 0, 0);
    m_iconLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_descriptionLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_descriptionLabel->setWordWrap(true);
    m_titleLabel->setObjectName(QStringLiteral("_winui_settings_card_title"));
    m_descriptionLabel->setObjectName(QStringLiteral("_winui_settings_card_description"));
    m_chevronLabel->setObjectName(QStringLiteral("_winui_settings_card_chevron"));
    m_chevronLabel->setFixedSize(Private::SettingsExpanderChevronBoxSize,
                                 Private::SettingsExpanderChevronBoxSize);
    m_chevronLabel->setAlignment(Qt::AlignCenter);
    m_chevronLabel->setVisible(false);
    // Decorative header children let the header host receive the gesture so
    // it can activate the card. The trailing widget deliberately remains a
    // normal mouse target (a transparent ancestor would disable its entire
    // subtree, including toggles and combo boxes).
    m_iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_descriptionLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_chevronLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    // SettingsCard.xaml: BodyStrongTextBlockStyle (14 px, inherited SemiBold
    // of the generic variable family). See issue #112.
    m_titleLabel->setFont(
            Private::winuiStrongFont(m_titleLabel->font(), Private::BodyStrongFontSize));

    m_headerLayout->addWidget(m_iconLabel, 0, 0, 2, 1);
    m_headerLayout->addWidget(m_titleLabel, 0, 1);
    m_headerLayout->addWidget(m_descriptionLabel, 1, 1);
    m_headerLayout->addWidget(m_chevronLabel, 0, 2, 2, 1, Qt::AlignVCenter);
    m_headerLayout->setColumnMinimumWidth(2, Private::SettingsExpanderChevronBoxSize);
    m_headerLayout->setColumnStretch(1, 1);
    m_headerHost->setLayout(m_headerLayout);
    m_rootLayout->addWidget(m_headerHost);
    m_rootLayout->addWidget(m_expandableHost);
    // Keep the header anchored to the top of the card. Without a trailing
    // stretch, QBoxLayout can redistribute a card's spare height between the
    // fixed header and the expanding host, moving the title as expansion
    // starts even though the header itself is fixed-height.
    m_rootLayout->addStretch(1);
    m_expandableHost->installEventFilter(this);
    m_expandableHost->setMaximumHeight(0);
    m_expandableHost->setVisible(false);

    connect(m_expansionAnimation, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) { setExpansionProgress(value.toReal()); });
    m_expansionAnimation->setObjectName(QStringLiteral("_winui_settings_card_expansion_animation"));
    updateInteractivity();
    refreshChevronState();
    refreshHeaderGeometry();
}

SettingsCard::~SettingsCard()
{
    if (m_expandableDestroyedConnection)
        disconnect(m_expandableDestroyedConnection);
    if (m_trailingDestroyedConnection)
        disconnect(m_trailingDestroyedConnection);
    if (m_expandableWidget)
        m_expandableWidget->removeEventFilter(this);
}

QString SettingsCard::title() const
{
    return m_titleLabel->text();
}
void SettingsCard::setTitle(const QString &title)
{
    if (this->title() == title)
        return;
    m_titleLabel->setText(title);
    m_headerWidth = -1;
    refreshHeaderGeometry();
    emit titleChanged(title);
}

QString SettingsCard::description() const
{
    return m_descriptionLabel->text();
}
void SettingsCard::setDescription(const QString &description)
{
    if (this->description() == description)
        return;
    m_descriptionLabel->setText(description);
    m_descriptionLabel->setVisible(!description.isEmpty());
    m_headerWidth = -1;
    refreshHeaderGeometry();
    emit descriptionChanged(description);
}

QIcon SettingsCard::icon() const
{
    return m_icon;
}
void SettingsCard::setIcon(const QIcon &icon)
{
    if (m_icon.cacheKey() == icon.cacheKey())
        return;
    m_icon = icon;
    refreshIconPixmap();
    refreshChevronState();
    m_iconLabel->setVisible(!icon.isNull());
    m_headerWidth = -1;
    refreshHeaderGeometry();
    emit iconChanged(icon);
}

QString SettingsCard::iconName() const
{
    return m_iconName;
}
void SettingsCard::setIconName(const QString &name)
{
    if (m_iconName == name)
        return;
    m_iconName = name;

    const QString key = name.trimmed().toLower();
    if (key == QLatin1String("add"))
        setIcon(WinUI3::icon(Icon::Add));
    else if (key == QLatin1String("back"))
        setIcon(WinUI3::icon(Icon::Back));
    else if (key == QLatin1String("check"))
        setIcon(WinUI3::icon(Icon::Check));
    else if (key == QLatin1String("delete"))
        setIcon(WinUI3::icon(Icon::Delete));
    else if (key == QLatin1String("edit"))
        setIcon(WinUI3::icon(Icon::Edit));
    else if (key == QLatin1String("folder"))
        setIcon(WinUI3::icon(Icon::Folder));
    else if (key == QLatin1String("home"))
        setIcon(WinUI3::icon(Icon::Home));
    else if (key == QLatin1String("info"))
        setIcon(WinUI3::icon(Icon::Info));
    else if (key == QLatin1String("more"))
        setIcon(WinUI3::icon(Icon::More));
    else if (key == QLatin1String("refresh"))
        setIcon(WinUI3::icon(Icon::Refresh));
    else if (key == QLatin1String("save"))
        setIcon(WinUI3::icon(Icon::Save));
    else if (key == QLatin1String("settings"))
        setIcon(WinUI3::icon(Icon::Settings));
    else if (key == QLatin1String("warning"))
        setIcon(WinUI3::icon(Icon::Warning));
    else
        setIcon(QIcon());
}

QString SettingsCard::trailingWidgetName() const
{
    return m_trailingWidgetName;
}
void SettingsCard::setTrailingWidgetName(const QString &name)
{
    m_trailingWidgetName = name;
    if (name.isEmpty()) {
        setTrailingWidget(nullptr);
        return;
    }
    if (QWidget *widget = findChild<QWidget *>(name)) {
        setTrailingWidget(widget);
    } else if (!m_trailingBindingPending) {
        // uic applies custom-widget properties before constructing nested
        // children. Resolve once the generated setupUi() has finished.
        m_trailingBindingPending = true;
        QMetaObject::invokeMethod(
                this,
                [this] {
                    m_trailingBindingPending = false;
                    if (!m_trailingWidgetName.isEmpty()) {
                        if (QWidget *widget = findChild<QWidget *>(m_trailingWidgetName))
                            setTrailingWidget(widget);
                    }
                },
                Qt::QueuedConnection);
    }
}

QString SettingsCard::expandableWidgetName() const
{
    return m_expandableWidgetName;
}
void SettingsCard::setExpandableWidgetName(const QString &name)
{
    m_expandableWidgetName = name;
    if (name.isEmpty()) {
        setExpandableWidget(nullptr);
        return;
    }
    if (QWidget *widget = findChild<QWidget *>(name)) {
        setExpandableWidget(widget);
    } else if (!m_expandableBindingPending) {
        m_expandableBindingPending = true;
        QMetaObject::invokeMethod(
                this,
                [this] {
                    m_expandableBindingPending = false;
                    if (!m_expandableWidgetName.isEmpty()) {
                        if (QWidget *widget = findChild<QWidget *>(m_expandableWidgetName))
                            setExpandableWidget(widget);
                    }
                },
                Qt::QueuedConnection);
    }
}

void SettingsCard::refreshIconPixmap()
{
    if (!m_icon.isNull()) {
        const Private::Tokens t = Private::tokens(palette());
        m_iconLabel->setPixmap(iconPixmap(m_icon, QSize(20, 20), devicePixelRatioF(),
                                          isEnabled() ? t.textPrimary : t.textDisabled,
                                          isEnabled() ? QIcon::Normal : QIcon::Disabled));
    }
}

void SettingsCard::refreshChevronState()
{
    if (!m_chevronLabel)
        return;
    // WinUI expander contract: the chevron rotates 0 -> 180 deg with
    // expansion progress instead of swapping Down/Up pixmaps. The base
    // artwork stays ChevronDown for any expandable card (LTR and RTL share
    // the vertical motion); collapsed non-expandable lanes keep the
    // directional Right/Left marker but stay hidden.
    const Icon glyph = m_expandableWidget          ? Icon::ChevronDown
            : layoutDirection() == Qt::RightToLeft ? Icon::ChevronLeft
                                                   : Icon::ChevronRight;
    const qreal angle = m_expandableWidget ? m_expansionProgress * 180.0 : 0.0;
    // Keep state on the stock QLabel child; the style's private primitive
    // consumes it and applies the continuous rotation directly to the active
    // painter, so this animation path allocates no rotated QPixmap.
    const int glyphValue = static_cast<int>(glyph);
    if (m_chevronLabel->property("_winui_settings_card_chevron_glyph").toInt() != glyphValue)
        m_chevronLabel->setProperty("_winui_settings_card_chevron_glyph", glyphValue);
    if (!qFuzzyCompare(m_chevronLabel->property("_winui_settings_card_chevron_rotation").toReal()
                               + 1.0,
                       angle + 1.0))
        m_chevronLabel->setProperty("_winui_settings_card_chevron_rotation", angle);
    m_chevronLabel->setVisible(m_expandableWidget != nullptr);
    update();
}

bool SettingsCard::isCardInteractive() const
{
    return m_expandableWidget != nullptr;
}

void SettingsCard::updateInteractivity()
{
    const bool interactive = isCardInteractive();
    if (!interactive)
        m_pressed = false;
    setFocusPolicy(interactive ? Qt::StrongFocus : Qt::NoFocus);
    if (!interactive)
        clearFocus();
    setCursor(interactive ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

QWidget *SettingsCard::trailingWidget() const
{
    return m_trailingWidget && m_headerLayout->indexOf(m_trailingWidget) >= 0
            ? m_trailingWidget.data()
            : nullptr;
}
void SettingsCard::setTrailingWidget(QWidget *widget)
{
    if (widget && widget == trailingWidget())
        return;
    if (m_trailingDestroyedConnection)
        disconnect(m_trailingDestroyedConnection);
    if (trailingWidget()) {
        m_headerLayout->removeWidget(m_trailingWidget);
        m_trailingWidget->setParent(nullptr);
    }
    m_trailingWidget = widget;
    if (widget) {
        widget->setParent(this);
        m_headerLayout->addWidget(widget, 0, 3, 2, 1, Qt::AlignVCenter);
        // The header height is fixed from the measured trailing widget; when
        // it is deleted the layout drops it, but only this hook recomputes
        // the height (mirrors the expandable-widget destroyed() path).
        const QPointer<QWidget> guarded = widget;
        m_trailingDestroyedConnection =
                connect(widget, &QObject::destroyed, this, [this, guarded] {
                    if (m_trailingWidget == guarded) {
                        m_trailingWidget = nullptr;
                        // The dying widget is still in the header layout
                        // during destroyed(), so refreshing synchronously
                        // would re-measure it. Defer until the layout has
                        // dropped the item (dropped entirely if this card
                        // is destroyed before the queued call runs).
                        QMetaObject::invokeMethod(
                                this,
                                [this] {
                                    m_headerWidth = -1;
                                    refreshHeaderGeometry();
                                    updateGeometry();
                                },
                                Qt::QueuedConnection);
                    }
                });
    }
    m_headerWidth = -1;
    refreshHeaderGeometry();
}

QWidget *SettingsCard::expandableWidget() const
{
    return m_expandableWidget;
}
void SettingsCard::setExpandableWidget(QWidget *widget)
{
    if (widget == m_expandableWidget)
        return;

    const bool wasExpanded = m_expanded;
    resetExpansionState();
    if (m_expandableDestroyedConnection)
        disconnect(m_expandableDestroyedConnection);
    if (m_expandableWidget) {
        m_expandableWidget->removeEventFilter(this);
        delete m_expandableHost->layout();
        m_expandableWidget->setParent(nullptr);
    }
    m_expandableWidget = widget;
    if (widget) {
        auto *layout = new QGridLayout(m_expandableHost);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        layout->setContentsMargins(Private::settingsExpanderContentMargins(rtl));
        layout->setRowMinimumHeight(0, Private::SettingsExpanderContentRowMinHeight);
        layout->addWidget(widget, 0, 0, Qt::AlignVCenter);
        widget->installEventFilter(this);
        const QPointer<QWidget> guarded = widget;
        m_expandableDestroyedConnection =
                connect(widget, &QObject::destroyed, this, [this, guarded] {
                    if (m_expandableWidget == guarded) {
                        m_expandableWidget = nullptr;
                        delete m_expandableHost->layout();
                        const bool wasExpanded = m_expanded;
                        resetExpansionState();
                        invalidateExpandableHeight();
                        updateInteractivity();
                        refreshHeaderGeometry();
                        updateGeometry();
                        if (wasExpanded)
                            emit expandedChanged(false);
                    }
                });
        widget->show();
    }
    invalidateExpandableHeight();
    updateInteractivity();
    refreshChevronState();
    m_headerWidth = -1;
    refreshHeaderGeometry();
    updateGeometry();
    if (wasExpanded)
        emit expandedChanged(false);
}

bool SettingsCard::isExpanded() const
{
    return m_expanded;
}
void SettingsCard::setExpanded(bool expanded)
{
    if (!m_expandableWidget)
        expanded = false;
    if (m_expanded == expanded)
        return;
    m_expanded = expanded;
    m_expandableHost->setVisible(true);
    m_expansionAnimation->stop();
    // Reversal continues from the current value: start at the live progress
    // so a mid-flight toggle does not jump back to an endpoint.
    m_expansionAnimation->setStartValue(m_expansionProgress);
    m_expansionAnimation->setEndValue(expanded ? 1.0 : 0.0);
    m_expansionAnimation->setDuration(Private::settingsExpanderDuration(expanded));
    m_expansionAnimation->setEasingCurve(Private::settingsExpanderCurve(expanded));
    if (Style::animationsAllowed())
        m_expansionAnimation->start();
    else
        setExpansionProgress(expanded ? 1.0 : 0.0);
    emit expandedChanged(expanded);
}

qreal SettingsCard::expansionProgress() const
{
    return m_expansionProgress;
}
void SettingsCard::setExpansionProgress(qreal progress)
{
    m_expansionProgress = qBound<qreal>(0.0, progress, 1.0);
    const int contentHeight = m_expandableWidget ? expandableContentHeight() : 0;
    const int hostHeight = qRound(contentHeight * m_expansionProgress);
    // A maximum alone caps the ordinary sizeHint. For height-for-width
    // content, also give the parent layout the measured minimum so it can
    // allocate enough room when the label wraps past its ordinary sizeHint.
    const QLayout *layout = m_expandableHost->layout();
    const int minimumHeight = layout && layout->hasHeightForWidth() ? hostHeight : 0;
    if (m_expandableHost->maximumHeight() != hostHeight
        || m_expandableHost->minimumHeight() != minimumHeight) {
        m_expandableHost->setMinimumHeight(minimumHeight);
        m_expandableHost->setMaximumHeight(hostHeight);
        // The animated host changes the SettingsCard's layout size hint.
        // Explicitly notify the parent layout when the card is nested in a
        // scroll-area layout. Without this, QBoxLayout can retain the
        // collapsed item height while the scroll area's body is already
        // negotiating the expanded minimum size, causing sibling cards to be
        // redistributed.
        updateGeometry();
    }
    if (qFuzzyIsNull(m_expansionProgress) && !m_expanded)
        m_expandableHost->setVisible(false);
    // The chevron rotates with the expansion value: every progress tick
    // re-renders the glyph so start/mid/end frames show continuous motion.
    refreshChevronState();
    // The header lives in a fixed-size host. The parent may still relayout to
    // accommodate the animated content, but title/description geometry is
    // independent of that changing height.
    update();
}

void SettingsCard::refreshHeaderGeometry()
{
    if (!m_headerHost || !m_headerLayout)
        return;

    // Run for construction as well as direction changes: an inherited RTL
    // direction is already present before this class receives changeEvent.
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    m_iconLabel->setContentsMargins(rtl ? 0 : Private::SettingsCardIconLeadingMargin, 0,
                                    rtl ? Private::SettingsCardIconLeadingMargin : 0, 0);
    m_headerLayout->setColumnMinimumWidth(
            2, m_expandableWidget ? Private::SettingsExpanderChevronBoxSize : 0);
    const QMargins headerMargins = m_headerLayout->contentsMargins();
    const int textLineHeight = qMax(m_titleLabel->fontMetrics().lineSpacing(),
                                    m_descriptionLabel->fontMetrics().lineSpacing());
    // Keep the normal card rhythm at one title line plus two description
    // lines; heightForWidth below still grows it when the text truly wraps
    // beyond that rhythm.
    const int standardHeaderHeight = headerMargins.top() + headerMargins.bottom()
            + m_headerLayout->verticalSpacing() + textLineHeight * 3;

    // The host gets a provisional default geometry before its parent lays out
    // the card.  Measuring word-wrapped labels there would freeze that
    // provisional height and make it depend on the trailing widget type.
    if (!isVisible()) {
        m_headerWidth = -1;
        m_headerHeight = standardHeaderHeight;
        if (m_headerHost->height() != standardHeaderHeight)
            m_headerHost->setFixedHeight(standardHeaderHeight);
        return;
    }

    const int width = m_headerHost->width();
    if (width <= 0)
        return;

    m_headerLayout->invalidate();
    m_headerLayout->activate();
    m_headerLayout->setGeometry(m_headerHost->rect());
    const int measuredHeight = m_headerLayout->hasHeightForWidth()
            ? m_headerLayout->heightForWidth(width)
            : m_headerLayout->sizeHint().height();
    const int preferredHeight = qMax(standardHeaderHeight, measuredHeight);
    if (preferredHeight <= 0)
        return;

    if (m_headerWidth == width && m_headerHeight == preferredHeight)
        return;
    m_headerWidth = width;
    m_headerHeight = preferredHeight;
    if (m_headerHost->height() != preferredHeight)
        m_headerHost->setFixedHeight(preferredHeight);
}

void SettingsCard::invalidateExpandableHeight()
{
    m_expandableHeightValid = false;
    m_expandableContentWidth = -1;
}

void SettingsCard::scheduleExpandableHeightRefresh()
{
    if (!m_expanded || m_expandableHeightRefreshPending) {
        return;
    }
    m_expandableHeightRefreshPending = true;
    QMetaObject::invokeMethod(
            this,
            [this] {
                m_expandableHeightRefreshPending = false;
                if (m_expandableWidget && m_expanded)
                    setExpansionProgress(m_expansionProgress);
            },
            Qt::QueuedConnection);
}

int SettingsCard::expandableContentHeight()
{
    if (!m_expandableWidget)
        return 0;

    const int width = m_expandableHost->width();
    if (!m_expandableHeightValid || m_expandableContentWidth != width) {
        const QLayout *layout = m_expandableHost->layout();
        const int height = layout->hasHeightForWidth() ? layout->heightForWidth(width)
                                                       : layout->sizeHint().height();
        m_expandableContentHeight = qMax(Private::SettingsExpanderContentMinHeight, height);
        m_expandableContentWidth = width;
        m_expandableHeightValid = true;
    }
    return m_expandableContentHeight;
}

void SettingsCard::resetExpansionState()
{
    m_expansionAnimation->stop();
    m_expansionProgress = 0.0;
    m_expandableHeightRefreshPending = false;
    m_expandableHost->setMinimumHeight(0);
    m_expandableHost->setMaximumHeight(0);
    m_expandableHost->setVisible(false);
    m_expanded = false;
    refreshChevronState();
}

bool SettingsCard::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_headerHost) {
        if (event->type() == QEvent::MouseButtonPress
            || event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const QPointF cardPosition =
                    m_headerHost->mapTo(this, Private::mousePositionPoint(mouse));
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            QMouseEvent forwarded(event->type(), cardPosition, Private::mouseGlobalPosition(mouse),
                                  mouse->button(), mouse->buttons(), mouse->modifiers(),
                                  mouse->pointingDevice());
#else
            QMouseEvent forwarded(event->type(), cardPosition, Private::mouseGlobalPosition(mouse),
                                  mouse->button(), mouse->buttons(), mouse->modifiers());
#endif
            QCoreApplication::sendEvent(this, &forwarded);
            event->accept();
            return true;
        }
        if (event->type() == QEvent::Leave) {
            m_pressed = false;
            update();
        }
    }
    if ((watched == m_expandableWidget || watched == m_expandableHost)
        && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize)) {
        invalidateExpandableHeight();
        scheduleExpandableHeightRefresh();
    }
    return QFrame::eventFilter(watched, event);
}

bool SettingsCard::headerContains(const QPoint &position) const
{
    return m_headerHost && m_headerHost->geometry().contains(position);
}

void SettingsCard::changeEvent(QEvent *event)
{
    const bool refreshHeader = event->type() == QEvent::ApplicationPaletteChange
            || event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
            || event->type() == QEvent::DevicePixelRatioChange
#endif
            || event->type() == QEvent::EnabledChange
            || event->type() == QEvent::LayoutDirectionChange;
    if (refreshHeader) {
        refreshIconPixmap();
        if (event->type() == QEvent::LayoutDirectionChange && m_expandableHost->layout()) {
            const bool rtl = layoutDirection() == Qt::RightToLeft;
            m_expandableHost->layout()->setContentsMargins(
                    Private::settingsExpanderContentMargins(rtl));
        }
    }
    QFrame::changeEvent(event);
    if (refreshHeader) {
        m_headerWidth = -1;
        refreshHeaderGeometry();
        refreshChevronState();
    }
}

void SettingsCard::hideEvent(QHideEvent *event)
{
    if (m_expansionAnimation->state() != QAbstractAnimation::Stopped) {
        m_expansionAnimation->stop();
        setExpansionProgress(m_expanded ? 1.0 : 0.0);
    }
    refreshChevronState();
    QFrame::hideEvent(event);
}

void SettingsCard::showEvent(QShowEvent *event)
{
    QFrame::showEvent(event);
    m_headerWidth = -1;
    refreshHeaderGeometry();
}

void SettingsCard::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    m_headerWidth = -1;
    refreshHeaderGeometry();
}

void SettingsCard::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);
    if (!m_expandableWidget || !m_chevronLabel || !m_chevronLabel->isVisible())
        return;

    QStyleOption option;
    option.initFrom(this);
    option.rect = QRect(m_chevronLabel->mapTo(this, QPoint(0, 0)), m_chevronLabel->size());
    QPainter painter(this);
    style()->drawPrimitive(PaintPrivate::SettingsCardChevronPrimitive, &option, &painter,
                           m_chevronLabel);
}

void SettingsCard::leaveEvent(QEvent *event)
{
    m_pressed = false;
    QFrame::leaveEvent(event);
}

void SettingsCard::mousePressEvent(QMouseEvent *event)
{
    // Trailing-only cards are dead to header presses: inner toggle/combo
    // widgets still receive their own clicks; the card never arms.
    if (isCardInteractive() && event->button() == Qt::LeftButton
        && headerContains(Private::mousePositionPoint(event))) {
        m_pressed = true;
        update();
        event->accept();
        return;
    }
    QFrame::mousePressEvent(event);
}

void SettingsCard::mouseReleaseEvent(QMouseEvent *event)
{
    const bool activate = isCardInteractive() && m_pressed && event->button() == Qt::LeftButton
            && headerContains(Private::mousePositionPoint(event));
    m_pressed = false;
    update();
    if (activate) {
        // Re-entrant activated(): slots may delete this card or clear the
        // expandable widget. Guard the tail so the post-emit dereference
        // of m_expandableWidget/m_expanded never touches freed memory.
        const QPointer<SettingsCard> guard(this);
        emit activated();
        if (guard.isNull())
            return;
        if (m_expandableWidget)
            setExpanded(!m_expanded);
        event->accept();
        return;
    }
    QFrame::mouseReleaseEvent(event);
}

void SettingsCard::keyPressEvent(QKeyEvent *event)
{
    if (isCardInteractive() && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Space)
        && !event->isAutoRepeat()) {
        // Same re-entrancy guard as mouseReleaseEvent: activated() slots
        // may delete this card or clear the expandable widget.
        const QPointer<SettingsCard> guard(this);
        emit activated();
        if (guard.isNull())
            return;
        if (m_expandableWidget)
            setExpanded(!m_expanded);
        event->accept();
        return;
    }
    QFrame::keyPressEvent(event);
}

} // namespace WinUI3
