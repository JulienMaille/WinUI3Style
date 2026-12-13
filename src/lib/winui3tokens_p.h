// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include <QColor>
#include <QMargins>
#include <QPalette>
#include <array>
#include <cstddef>
#include <cmath>

namespace WinUI3::Private {

constexpr int FasterDuration = 83;
constexpr int FastDuration = 167;
// Fluent layout ramp (Microsoft Learn "Content layout and spacing"): 8 epx
// between sibling controls, 12 epx between content areas, 24 epx for the
// standard desktop window gutter (12 epx below a 640 epx window width, which
// Qt's single metric cannot express). Qt's QLayout defaults consume these
// through PM_Layout*; they are a consistency extension, not a WinUI control
// template value.
//
// Compact is a judgment extension too: the pinned Compact.xaml only shrinks
// controls (editors 32 -> 24, ListView 40 -> 32, ...), it defines no layout
// gutter. Each value takes one step down the Fluent ramp (8 -> 4, 12 -> 8,
// 24 -> 16): all stay on the 4 px grid that every Windows scale plateau
// renders as whole pixels, the ordering spacing < content < window is kept,
// and none becomes 0, which Fluent reserves for flush edges (6 and 10 are
// icon-alignment nudges, not layout gaps).
constexpr int LayoutSpacing = 8;
constexpr int CompactLayoutSpacing = 4;
constexpr int LayoutContentMargin = 12;
constexpr int CompactLayoutContentMargin = 8;
constexpr int LayoutWindowMargin = 24;
constexpr int CompactLayoutWindowMargin = 16;
// AnimatedAcceptVisualSource uses the fast control transition for the
// NormalOffToNormalOn segment. AnimatedIcon starts playback at that segment's
// Start marker, so frames preceding the marker must not become an extra hold.
constexpr int CheckBoxDuration = FastDuration;
constexpr int NormalDuration = 250;
// SettingsExpander.xaml motion (docs/coverage.md SettingsCard row): the two
// directions have deliberately asymmetric durations.
constexpr int SettingsExpanderExpandDuration = 333;
constexpr int SettingsExpanderCollapseDuration = 167;
constexpr int SettingsExpanderChevronGlyphSize = 16;
constexpr int SettingsExpanderChevronBoxSize = 32;
constexpr int SettingsExpanderChevronMargin = 8;
// SettingsControls templates pinned in docs/coverage.md (issue #56).
constexpr int SettingsCardPadding = 16;
constexpr int SettingsCardBorderThickness = 1;
constexpr int SettingsExpanderContentMinHeight = 52 - 2 + 1;
constexpr int SettingsExpanderContentRowMinHeight = SettingsExpanderContentMinHeight - 7 - 9;
constexpr int SettingsCardIconLeadingMargin = 2;
constexpr int SettingsCardIconTrailingMargin = 20;
inline QMargins settingsExpanderContentMargins(bool rtl)
{
    // ItemPadding 58,8,44,8 + content border 1,0,1,1 + item border 0,1,0,0
    // + presenter Margin 0,-2,0,0. Header also includes its 1 px border.
    return rtl ? QMargins(45, 7, 59, 9) : QMargins(59, 7, 45, 9);
}
// Item-view consistency extensions: docs/coverage.md, not WinUI Compact templates.
constexpr int CompactTableRowHeight = 28;
constexpr int CompactItemViewHeaderHeight = 24;
constexpr int CompactItemViewHeaderVerticalPadding = 2;
constexpr qreal ControlRadius = 4.0;
// QDial follows the radial gauge idiom of CommunityToolkit's RadialGauge
// (CommunityToolkit/Windows a2fa47ad, components/RadialGauge): MinAngle -150 /
// MaxAngle 150 is a 300 degree sweep, the same span QDial draws when not
// wrapping; ScaleWidth 12 (% of radius), NeedleLength 58, NeedleWidth 5,
// TickLength 6, TickWidth 2 and TickPadding 24 are its documented defaults.
// QDial itself is not on the Compact Sizing page, so these are proportional to
// the widget and density-invariant.
constexpr qreal DialScaleWidthRatio = 0.12;
constexpr int DialScaleWidthMinimum = 4; // Fluent control stroke family
constexpr int DialScaleWidthMaximum = 16;
constexpr qreal DialNeedleLengthRatio = 0.58;
constexpr qreal DialNeedleWidthRatio = 0.05;
constexpr qreal DialTickLengthRatio = 0.06;
constexpr qreal DialTickWidthRatio = 0.02;
constexpr qreal DialTickPaddingRatio = 0.24;
// Issue #244: the combo-popup selection marker (16 px long, 3 px thick,
// 1.5 px radius, `selectionAccent`) rotated for a horizontal toolbar row.
constexpr qreal ToolbarTogglePillWidth = 16.0;
constexpr qreal ToolbarTogglePillHeight = 3.0;
constexpr qreal ToolbarTogglePillRadius = 1.5;
// KeyTip-derived shortcut badges: 20 px cap height, 4 px gap, 6 px horizontal
// inset, 12 px body text. Geometry is pinned here, never copied into paint.
constexpr int ShortcutKeycapHeight = 20;
constexpr int ShortcutKeycapGap = 4;
constexpr int ShortcutKeycapPadding = 6;
constexpr int ShortcutSeparatorPadding = 2;
constexpr int ShortcutChordBreakGap = 10;
constexpr qreal ShortcutChordDotRadius = 3.0;
constexpr int ShortcutKeycapFontSize = 12;
constexpr int ShortcutFieldTextInset = 10;
// At the pinned microsoft-ui-xaml commit (9f89c2da) the text-bearing control
// templates use asymmetric vertical padding whose bottom inset is larger than
// its top inset. The ContentPresenter/TextBlock centres content inside that
// box, so its centre is half a pixel above the geometric centre. Qt integer
// rects round that to one logical pixel, which is the #119 one-pixel-too-low
// defect. Pinned pairs (left,top,right,bottom):
//   Button:           Button_themeresources.xaml          11,5,11,6
//   TextBox:          Common_themeresources.xaml          10,5,6,6
//   ComboBox:         ComboBox_themeresources.xaml        12,5,0,7
//   ComboBoxItem:     ComboBox_themeresources.xaml        11,5,11,7
//   MenuFlyoutItem:   MenuFlyout_themeresources.xaml      11,8,11,9
//   TabView selected: TabView_themeresources.xaml          9,3,5,4
// Keep the pair and its derived offset here so paint and tests cannot drift.
constexpr int ButtonPaddingTop = 5;
constexpr int ButtonPaddingBottom = 6;
constexpr int WinuiVerticalContentCenterOffset = 1;
// TextBlock_themeresources.xaml (microsoft-ui-xaml 9f89c2da): BaseTextBlockStyle
// inherits XamlAutoFontFamily + SemiBold into Title/BodyStrong; only the size
// differs. XamlAutoFontFamily is the generic Segoe UI Variable family, whose
// optical-size axis tracks the requested pixel size (issue #112).
constexpr const char *VariableFontFamily = "Segoe UI Variable";
constexpr const char *TextFontFamily = "Segoe UI Variable Text";
constexpr const char *StaticFontFamily = "Segoe UI";
constexpr int TitleFontSize = 28;
constexpr int SubtitleFontSize = 20;
constexpr int BodyStrongFontSize = 14;
constexpr int TitleFontWeight = 600; // QFont::DemiBold, mapped to the exact Semibold face
// TextBox_themeresources_perf2026.xaml: reflected absolute 0,0 -> 0,2
// elevation brush, strong stop at 0.5; TextControlBorderThemeThickness is 1.
constexpr qreal EditorBorderThickness = 1.0;
constexpr qreal EditorElevationGradientHeight = 2.0;
constexpr qreal EditorElevationStrongStop = 0.5;
constexpr qreal OverlayRadius = 8.0;
// WinUI `DefaultToolTipStyle` (ToolTip_themeresources.xaml): a 1 px border,
// the asymmetric `ToolTipBorderPadding` 9,6,9,8 and a 12 px content size.
// Qt's QTipLabel margin is one symmetric value plus a leading indent, so the
// style re-lays the label out with these margins on its first Show.
constexpr int TooltipBorderWidth = 1;
constexpr int TooltipPaddingLeft = 9;
constexpr int TooltipPaddingTop = 6;
constexpr int TooltipPaddingRight = 9;
constexpr int TooltipPaddingBottom = 8;
constexpr int TooltipMaximumWidth = 320;
constexpr int TooltipContentFontSize = 12;
inline QMargins tooltipContentMargins()
{
    return QMargins(TooltipBorderWidth + TooltipPaddingLeft, TooltipBorderWidth + TooltipPaddingTop,
                    TooltipBorderWidth + TooltipPaddingRight,
                    TooltipBorderWidth + TooltipPaddingBottom);
}
// Group cards over a live material veil to 178 so Mica shows through; opaque
// windows keep the full card tone. One definition shared by the group frame
// and the resting subtle button inside it (same surface, same alpha).
// Docking extends Standard/Compact editor minima while retaining existing command metrics.
constexpr int DockTitleHeight = 32;
constexpr int CompactDockTitleHeight = 24;
constexpr int DockTitleInset = 8;
constexpr int DockTitleButtonExtent = 20;
constexpr int DockTitleIconExtent = 10;
constexpr int DockTitleButtonGap = 1;
// Pull the command out by its own glyph padding so the outermost ink edge
// shares the title's 8 px content inset with the first glyph of the caption.
constexpr int DockTitleButtonInset =
        DockTitleInset - (DockTitleButtonExtent - DockTitleIconExtent) / 2;
// QMdiSubWindow header (consistency extension from the pinned TitleBar
// metrics, issue #275): SH_TitleBar_NoBorder is on (matching the default
// Windows style), so the header paints to the subwindow edges at 32 Standard /
// 24 Compact (dock-title rule for Compact) with no 4 px frame band.
constexpr int MdiTitleHeight = 32;
constexpr int MdiCompactTitleHeight = 24;
constexpr int MdiTitleButtonExtent = 32;
constexpr int MdiTitleIconExtent = 16;
// Trailing caption-width slots (measured on the default Windows style):
// 46 px buttons / 42 px close in Standard density, scaled to Compact.
constexpr int MdiCaptionButtonWidth = 46;
constexpr int MdiCompactCaptionButtonWidth = 34;
constexpr int MdiCloseButtonWidth = 42;
constexpr int MdiCompactCloseButtonWidth = 32;
// QMdiSubWindow is a window frame, not a card: its outer corners follow the
// Windows 11 window rounding (8 px), not ControlCornerRadius.
constexpr qreal MdiFrameRadius = 8.0;
constexpr int VeiledCardAlpha = 178;
inline QColor veiledCard(const QColor &layer, bool onBackdrop)
{
    if (!onBackdrop)
        return layer;
    QColor card = layer;
    card.setAlpha(qMin(card.alpha(), VeiledCardAlpha));
    return card;
}
// In-card erase-then-fill refill tone: the card parent paints while enabled,
// so its fill resolves Active Base with a min-clamp veil (veiledCard, the
// same recipe CC_GroupBox paints). The child option palette may carry the
// Disabled group (dark Disabled Base is white@8); force-clamping that role
// would produce white@178 — an opaque light slab over dark Mica. Reading the
// Active group reproduces the card tone exactly. Same faint-role caution as
// the scrollbar groove
// (disabledBarGrooveKeepsRoleAlpha): never force alpha onto a faint role,
// never read tone from a Disabled-group palette.
inline QColor cardRefillTone(const QPalette &palette, bool onBackdrop)
{
    return veiledCard(palette.color(QPalette::Active, QPalette::Base), onBackdrop);
}
struct Tokens
{
    bool dark = false;
    QColor textPrimary;
    QColor textSecondary;
    QColor textTertiary;
    QColor textDisabled;
    QColor surface;
    QColor layer;
    QColor control;
    QColor controlHover;
    QColor controlPressed;
    QColor controlDisabled;
    QColor subtleHover;
    QColor subtlePressed;
    QColor stroke;
    QColor cardStroke;
    QColor strokeSecondary;
    QColor strokeStrong;
    QColor accentStroke;
    QColor accentStrokeSecondary;
    QColor focusOuter;
    QColor focusInner;
    // WinUI keeps selection and control-fill roles distinct even when the
    // platform accent happens to make them visually similar.
    QColor selectionAccent;
    QColor accentFill;
    QColor accentFillHover;
    QColor accentFillPressed;
    QColor accentFillDisabled;
    // WinUI's check/radio/toggle templates always use white ink on their
    // accent fill. Keep this separate from textOnAccentPrimary, which is
    // contrast-resolved so arbitrary custom accent buttons remain readable.
    QColor controlOnAccentPrimary;
    QColor controlOnAccentDisabled;
    QColor textOnAccentPrimary;
    QColor textOnAccentSecondary;
    QColor textOnAccentDisabled;
    // ToggleSwitch off-track ramp + editor focused fills live here so paint
    // paths cannot fork their own numeric literals (source-contract gate).
    QColor toggleOff;
    QColor toggleOffHover;
    QColor toggleOffPressed;
    QColor editorFocusedFill;
    // Flyout/popup hairline stroke and selected-tab surface.
    QColor flyoutStroke;
    // MenuFlyout separators and ContentDialog command separators use distinct
    // DividerStrokeColorDefaultBrush / CardStrokeColorDefaultBrush resources.
    QColor menuSeparatorStroke;
    QColor dialogSeparatorStroke;
    // Issue #272: QSplitter has no WinUI template, so its grip stays on the
    // pinned divider/control-stroke ramp instead of sharing the ScrollBar
    // thumb's ControlStrongFillColorDefaultBrush. Common_themeresources_any.xaml
    // (microsoft-ui-xaml 9f89c2da): DividerStrokeColorDefault #0F000000 Light /
    // #15FFFFFF Dark, ControlStrokeColorSecondary #29000000 / #18FFFFFF.
    QColor splitterStroke;
    QColor splitterStrokeHover;
    QColor selectedTabFill;
    // DataGrid-like header band. Dark rests a touch above the alternate row;
    // light must sit a touch BELOW it so the header reads as a distinct band
    // in both themes (issue #63 follow-up: light header was brighter than rows).
    QColor tableHeaderFill;
    // Slider thumb outer ring.
    QColor sliderThumbOuter;
    // Tooltip surface. Its outline is shared with Button (t.stroke /
    // t.strokeSecondary via controlSurface), so no tooltip stroke/shadow token.
    QColor tooltipFill;
    // ContentDialog command-footer base and smoke scrim.
    QColor dialogCommandFill;
    QColor dialogScrim;
    QColor danger;
    // Windows caption-button reds for the MDI header close button (issue
    // #275): derived from the pinned danger token exactly as the Destructive
    // button role derives its hover/pressed states.
    QColor captionCloseHover;
    QColor captionClosePressed;
};

inline QColor mix(const QColor &a, const QColor &b, qreal amount)
{
    amount = qBound<qreal>(0.0, amount, 1.0);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * amount,
                            a.greenF() + (b.greenF() - a.greenF()) * amount,
                            a.blueF() + (b.blueF() - a.blueF()) * amount,
                            a.alphaF() + (b.alphaF() - a.alphaF()) * amount);
}

inline QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

// Dark-theme decision from the Window role. Rec.709 luma weights (the
// perceptual standard; qGray's 11/16/5 weights overstate red and blue), with
// the flip at 128: every neutral gray classifies exactly as the previous
// qGray rule did, so the standard palettes (32,32,32 dark / 243,243,243
// light) and every gray-based test assertion are unchanged. Alpha is
// ignored: Window roles are opaque by contract.
inline bool windowIsDark(const QColor &window)
{
    const qreal luma = 0.2126 * window.red() + 0.7152 * window.green() + 0.0722 * window.blue();
    return luma < 128.0;
}
// Opaque flyout/toolbar surface, derived from the palette Window color with a
// fixed per-theme lift so popup and window fills keep their WinUI relationship
// for any palette rather than only for the default one. Reproduces the
// previous hardcoded values exactly for the default palette
// (#202020 -> #2C2C2C dark, #F3F3F3 -> #FCFCFC light).
inline QColor popupSurfaceColor(const QPalette &palette)
{
    const QColor window = palette.color(QPalette::Window);
    const int lift = windowIsDark(window) ? 12 : 9;
    return QColor(qMin(255, window.red() + lift), qMin(255, window.green() + lift),
                  qMin(255, window.blue() + lift));
}

inline qreal relativeLuminance(const QColor &color)
{
    const auto channel = [](qreal value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF())
            + 0.0722 * channel(color.blueF());
}

inline QColor contrastText(const QColor &background)
{
    const qreal luminance = relativeLuminance(background);
    const qreal contrastWithBlack = (luminance + 0.05) / 0.05;
    const qreal contrastWithWhite = 1.05 / (luminance + 0.05);
    return contrastWithBlack >= contrastWithWhite ? QColor(Qt::black) : QColor(Qt::white);
}

// ContentDialog command-footer base and smoke-layer scrim. Fixed WinUI
// values, not palette derivations; explicit-dark helpers so call sites with
// a theme flag (e.g. prepareContentDialogState on a stale palette) cannot
// read the wrong theme from a palette-derived token.
inline QColor dialogCommandFillColor(bool dark)
{
    return dark ? QColor(0x20, 0x20, 0x20) : QColor(0xF3, 0xF3, 0xF3);
}
inline QColor dialogScrimColor()
{
    return QColor(0, 0, 0, 0x4D);
}

inline Tokens buildTokens(const QPalette &palette)
{
    Tokens t;
    // Palette anchors. Most WinUI tokens are alpha-modulated versions of the
    // text ink or the paper color, so overriding the application or widget
    // palette propagates through the whole ramp. Only states with no
    // QPalette role (hover elevations, accent strokes, danger) stay pinned to
    // their WinUI constants below. For the palette built by
    // WinUI3::standardPalette() every derivation here reproduces the original
    // hardcoded theme values exactly (guarded by
    // tst_winui3style::paletteDerivedTokensMatchWinUIConstants).
    const QColor ink = palette.color(QPalette::WindowText);
    t.dark = windowIsDark(palette.color(QPalette::Window));
    t.textPrimary = ink;
    t.textSecondary = withAlpha(ink, t.dark ? 197 : 158);
    t.textTertiary = withAlpha(ink, t.dark ? 135 : 114);
    t.textDisabled = withAlpha(ink, t.dark ? 93 : 92);
    t.surface = palette.color(QPalette::Window);
    t.layer = palette.color(QPalette::Base);
    t.control = palette.color(QPalette::Button);
    // Hover fills: the dark ramp overlays the ink; the light ramp sits white
    // cards on top of a darker window, so it blends the control fill with the
    // paper beneath. Pressed either fades the overlay or pushes toward ink.
    t.controlHover = t.dark ? withAlpha(ink, 21) : withAlpha(mix(t.control, t.surface, 0.5), 128);
    // Light pressed must land visibly darker than the resting fill; an
    // alpha-only change over the light window reads as no response. 26/255 of
    // the way from the control fill to ink reproduces WinUI
    // ControlFillColorTertiary (#E5E5E5) at the control opacity exactly.
    t.controlPressed =
            t.dark ? withAlpha(ink, 8) : withAlpha(mix(t.control, ink, 26.0 / 255.0), 179);
    t.controlDisabled = palette.color(QPalette::Disabled, QPalette::Button);
    // WinUI SubtleFill ramp. MenuFlyout maps item PointerOver/Pressed to
    // SubtleFillColorSecondary/Tertiary: Default #0FFFFFFF/#0AFFFFFF,
    // Light #09000000/#06000000.
    t.subtleHover = withAlpha(ink, t.dark ? 15 : 9);
    t.subtlePressed = withAlpha(ink, t.dark ? 10 : 6);
    t.stroke = palette.color(QPalette::Mid);
    // ExpanderContentBorderBrush = CardStrokeColorDefault, not ControlStroke.
    t.cardStroke = QColor(0, 0, 0, t.dark ? 25 : 15);
    t.strokeSecondary = palette.color(QPalette::Midlight);
    t.strokeStrong = withAlpha(ink, t.dark ? 139 : 114);
    t.accentStroke = QColor(255, 255, 255, 20);
    t.accentStrokeSecondary = t.dark ? QColor(0, 0, 0, 35) : QColor(0, 0, 0, 102);
    t.focusOuter = t.dark ? Qt::white : Qt::black;
    t.focusInner = t.dark ? Qt::black : Qt::white;
    t.selectionAccent = palette.color(QPalette::Highlight);
    // WinUI AccentFillColorDefault is the ramp tint of the selection accent
    // (Light2 in Dark, Dark1 in Light). Our standard palette already stores
    // that tint in the Accent role, so trust it there. But palettes that
    // carry the raw accent in both roles (a proxy Highlight override copied
    // into Accent, or a foreign palette such as Designer's form preview)
    // would paint checked controls the ugly saturated raw accent: derive
    // the ramp tint from Highlight in that case.
    t.accentFill = t.selectionAccent;
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    {
        const QColor accentRole = palette.color(QPalette::Accent);
        if (accentRole.isValid() && accentRole != t.selectionAccent)
            t.accentFill = accentRole;
        else
            t.accentFill = mix(t.selectionAccent, t.dark ? QColor(Qt::white) : QColor(Qt::black),
                               t.dark ? 0.32 : 0.18);
    }
#else
    t.accentFill = mix(t.selectionAccent, t.dark ? QColor(Qt::white) : QColor(Qt::black),
                       t.dark ? 0.32 : 0.18);
#endif
    // WinUI maps pointer-over and pressed AccentFill brushes to the same
    // accent-ramp colour at 90% and 80% opacity. Do not synthesize unrelated
    // lighter/darker hues here.
    t.accentFillHover = t.accentFill;
    t.accentFillHover.setAlphaF(t.accentFill.alphaF() * 0.9);
    t.accentFillPressed = t.accentFill;
    t.accentFillPressed.setAlphaF(t.accentFill.alphaF() * 0.8);
    t.accentFillDisabled = t.dark ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 55);
    // CheckBox, RadioButton and ToggleSwitch use TextOnAccentFillColorPrimary
    // for their checked glyph/knob: black in Dark, white in Light.
    t.controlOnAccentPrimary = t.dark ? QColor(Qt::black) : QColor(Qt::white);
    t.controlOnAccentDisabled = t.dark ? QColor(255, 255, 255, 135) : QColor(Qt::white);
    // WinUI's TextOnAccentFillColorPrimary is a theme resource, not a
    // contrast calculation: white in Light and black in Dark.
    t.textOnAccentPrimary = t.dark ? QColor(Qt::black) : QColor(Qt::white);
    t.textOnAccentSecondary = t.dark ? QColor(0, 0, 0, 128) : QColor(255, 255, 255, 179);
    t.textOnAccentDisabled = t.textOnAccentPrimary;
    t.textOnAccentDisabled.setAlpha(135);
    // Off/disabled toggle track ramp (moved out of winui3buttons_p.cpp so
    // numeric literals live in exactly one home).
    t.toggleOff = t.dark ? QColor(0, 0, 0, 25) : QColor(0, 0, 0, 6);
    t.toggleOffHover = t.dark ? QColor(255, 255, 255, 11) : QColor(0, 0, 0, 15);
    t.toggleOffPressed = t.dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 24);
    t.editorFocusedFill = t.dark ? QColor(30, 30, 30, 179) : QColor(255, 255, 255);
    t.flyoutStroke = t.dark ? QColor(0, 0, 0, 51) : QColor(0, 0, 0, 15);
    t.selectedTabFill = t.dark ? QColor(44, 44, 44) : QColor(251, 251, 251);
    // Dark keeps the Base layer (a touch above the alternate row). Light blends
    // the alternate row a few steps toward the ink so the resolved header band
    // lands just below the alternate row instead of above the odd rows.
    t.tableHeaderFill = t.dark ? t.layer : mix(palette.color(QPalette::AlternateBase), ink, 0.05);
    t.sliderThumbOuter = t.dark ? QColor(69, 69, 69) : QColor(255, 255, 255);
    // WinUI `DefaultToolTipStyle` paints `AcrylicInAppFillColorDefaultBrush`
    // with `BackgroundSizing=InnerBorderEdge`, so the pinned surface is the
    // brush's FallbackColor (#2C2C2C Dark, #F9F9F9 Light). Live Gallery review
    // found the tooltip outline identical to a Button's, so the stroke uses
    // the shared ControlElevationBorderBrush tokens (t.stroke /
    // t.strokeSecondary) through controlSurface; no tooltip-only token.
    t.tooltipFill = t.dark ? QColor(44, 44, 44) : QColor(249, 249, 249);
    t.menuSeparatorStroke = t.dark ? QColor(255, 255, 255, 21) : QColor(0, 0, 0, 15);
    t.dialogSeparatorStroke = t.dark ? QColor(0, 0, 0, 25) : QColor(0, 0, 0, 15);
    t.splitterStroke = t.dark ? QColor(255, 255, 255, 21) : QColor(0, 0, 0, 15);
    t.splitterStrokeHover = t.dark ? QColor(255, 255, 255, 24) : QColor(0, 0, 0, 41);
    // ContentDialog command-footer base (LayerFill derivation input) and
    // smoke-layer scrim; fixed WinUI values, not palette derivations.
    t.dialogCommandFill = dialogCommandFillColor(t.dark);
    t.dialogScrim = dialogScrimColor();
    t.danger = QColor(196, 43, 28);
    t.captionCloseHover = t.danger.lighter(112);
    t.captionClosePressed = t.danger.darker(112);
    return t;
}

inline Tokens tokens(const QPalette &palette)
{
    // QPalette::cacheKey() changes with the palette's contents, including
    // widget-local overrides and runtime accent/theme updates. A small
    // thread-local ring avoids locks and heap allocations in paint paths
    // while bounding retained palette variants.
    struct CacheEntry
    {
        qint64 key = 0;
        bool valid = false;
        Tokens value;
        // Palette inputs actually consumed by buildTokens(): guards against
        // cacheKey() collisions/wraparound returning stale Tokens for a
        // different palette. Compared only on a key hit, so the common path
        // stays a single integer compare.
        bool dark = false;
        QColor window;
        QColor ink;
        QColor control;
        QColor controlDisabled;
        QColor stroke;
        QColor strokeSecondary;
        QColor selectionAccent;
        QColor base;
        QColor alternateBase;
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        QColor accentFill;
#endif
    };
    thread_local std::array<CacheEntry, 8> cache;
    thread_local std::size_t next = 0;

    const qint64 key = palette.cacheKey();
    const QColor window = palette.color(QPalette::Window);
    const QColor ink = palette.color(QPalette::WindowText);
    const QColor control = palette.color(QPalette::Button);
    const QColor controlDisabled = palette.color(QPalette::Disabled, QPalette::Button);
    const QColor stroke = palette.color(QPalette::Mid);
    const QColor strokeSecondary = palette.color(QPalette::Midlight);
    const QColor selectionAccent = palette.color(QPalette::Highlight);
    const QColor base = palette.color(QPalette::Base);
    const QColor alternateBase = palette.color(QPalette::AlternateBase);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    const QColor accentFill = palette.color(QPalette::Accent);
#endif
    const bool dark = windowIsDark(window);
    for (const CacheEntry &entry : cache) {
        if (!entry.valid || entry.key != key)
            continue;
        if (entry.dark != dark || entry.window != window || entry.ink != ink
            || entry.control != control || entry.controlDisabled != controlDisabled
            || entry.stroke != stroke || entry.strokeSecondary != strokeSecondary
            || entry.selectionAccent != selectionAccent || entry.base != base
            || entry.alternateBase != alternateBase
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
            || entry.accentFill != accentFill
#endif
        )
            continue; // cacheKey collision: rebuild below instead of reusing.
        return entry.value;
    }

    CacheEntry &entry = cache[next++ % cache.size()];
    entry.value = buildTokens(palette);
    entry.key = key;
    entry.dark = dark;
    entry.window = window;
    entry.ink = ink;
    entry.control = control;
    entry.controlDisabled = controlDisabled;
    entry.stroke = stroke;
    entry.strokeSecondary = strokeSecondary;
    entry.selectionAccent = selectionAccent;
    entry.base = base;
    entry.alternateBase = alternateBase;
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    entry.accentFill = accentFill;
#endif
    entry.valid = true;
    return entry.value;
}

} // namespace WinUI3::Private
