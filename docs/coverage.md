# Control coverage ledger

## Designer tree editor double-draw (2026-12-13)

Mapping unchanged: `QTreeView`/`QListView`/`QTableView` rows keep their
existing item-view mapping; this is a defect fix in the shared
`CE_ItemViewItem` paint path, not a new control mapping.

Defect: in Qt Designer, selecting a non-editable property-editor cell
(e.g. the `geometry` value `[0,0,480x180]`) opens a persistent editor over
the cell on selection. The editor paints its text inset from the cell
edge while the style also painted the delegate text underneath at
`SE_ItemViewItemText`, so the value showed doubled, offset by a few
pixels. Qt omits any editing state for such persistent editors, which is
why the existing table-only editor suppression never applied to trees.

Fix: `ItemViewEditorTracker` (formerly table-only) now tracks live
editors for every `QAbstractItemView`, and `CE_ItemViewItem` suppresses
the display text of any cell a tracked editor overlaps. Live editors
remain the only text source in that cell either way.

Evidence: `treeEditingPaintContract` (`tst_winui3views.cpp`) opens a real
persistent editor on a non-editable `QTreeWidget` cell and asserts the
tracked-editor property, the editor/cell overlap geometry, and that the
rendered cell is pixel-identical to the same cell rendered without
display text. It was RED before the fix (text painted underneath) and is
GREEN now; `tableEditingPaintContract` still passes. Full serial suite:
94/96 pass; the remaining `winui3style_image_comparison_contract` and
`winui3style_snapshot_matrix` failures are a local Pillow
`get_flattened_data` environment error that fires before any pixel
comparison and is unrelated to this change. Live Qt Designer replay
(2026-12-13): a 480x180 form's `geometry` cell was clicked in the real
Designer property editor — with the stale pre-fix Release plugin the
value doubled (captured), with the rebuilt Release plugin it paints
once, and a second group cell (`sizePolicy`) plus a repeat geometry
click also paint once each. Note Designer loads the Release plugin
(`qwinui3style.dll`), so a Debug-only build does not update a running
Designer. The item-view rows stay at their current status, not verified,
pending the broader live WinUI comparison.

## Stock subclass audit: QFontComboBox and QUndoView (2026-12-09)

Mapping: `QFontComboBox` is a `QComboBox` and `QUndoView` is a `QListView`
(`qfontcombobox.h` / `qundoview.h`), so the qobject_cast-based style paths apply
unchanged; no subclass-specific paint was added.

Evidence: `winui3style_subclasses_unit` (`tests/tst_winui3subclasses.cpp`)
asserts, Standard and Compact, that QFontComboBox reports the mapped ComboBox
frame width and arrow rect and renders a closed surface pixel-identical to a
plain QComboBox with the same option, and that its popup container carries the
mapped `0,4,0,4` margins. QUndoView rows measure the mapped 40/32 px ListView
height, and a selected row paints the 3 px accent selection marker at the
viewport's leading edge.

Limitation: QFontComboBox's popup rows are owned by Qt's private
`QFontFamilyDelegate`, a plain `QAbstractItemDelegate` whose `sizeHint()` and
`paint()` never call QStyle. The ComboBoxItem row height and the mapped item
paint therefore cannot apply to that popup; the style still owns the closed
combo and the popup container surface. Fixing the rows needs a delegate or
widget replacement, which the no-custom-widget rule excludes.

Status: source-audited for both; the font popup rows stay a documented
Qt-owned hole.

## QStyle parity pass against qlementine (2026-12-08)

Third-party reference: `oclero/qlementine` `dev` @ `ed5dafb` (2026-12-06) was read
as an implementation clue only (METHODOLOGY §2); every adopted behavior below is
pinned to a Microsoft source, and qlementine's own values were not copied where
they disagree with WinUI (for example its
`SH_ScrollBar_LeftClickAbsolutePosition = 1` is the opposite of WinUI's
track-paging scrollbar). Three areas were mapped.

### Fluent layout metrics (consistency extension)

Qt's generic `PM_Layout*` family has no WinUI control equivalent, so this is a
consistency extension, not an official template value. Values follow Microsoft's
Fluent layout guidance ([Content layout and
spacing](https://learn.microsoft.com/windows/apps/design/style/spacing),
[Alignment, margin, and
padding](https://learn.microsoft.com/windows/apps/develop/ui/alignment-margin-padding)):
8 epx between sibling controls, 12 epx between content areas, and 24 epx for the
standard desktop window gutter (12 epx applies only below a 640 epx window
width, which Qt's single metric cannot express). `PM_Layout*Margin` keeps
QCommonStyle's window/child split: 24 when the option carries `State_Window` or
the widget is a window, 12 otherwise. `PM_LayoutHorizontalSpacing` and
`PM_LayoutVerticalSpacing` are 8. Tokens: `LayoutSpacing`, `LayoutContentMargin`
and `LayoutWindowMargin` in `winui3tokens_p.h`.

Compact is a further judgment extension: the pinned `Compact.xaml` only shrinks
controls (editors 32→24, ListView 40→32, TreeView 28→24, …) and defines no
layout gutter. Each value therefore takes exactly one step down the Fluent ramp:
spacing 8→4, content margin 12→8, window gutter 24→16. All six values stay on
the 4 px grid that every Windows scale plateau renders as whole pixels; the
ordering spacing < content < window is preserved; and none becomes 0, which
Fluent reserves for flush edges (6 and 10 are icon-alignment nudges, not layout
gaps). Tokens: `CompactLayoutSpacing`, `CompactLayoutContentMargin` and
`CompactLayoutWindowMargin`.

Evidence: `layoutMetricsFollowFluentSpacing` is Standard/Compact-parametrized
and pins both spacings, all four child margins, the window margin and the
option-driven window split against literal ramp values. It was RED on the
Compact row with density ignored (Standard 8/12/24 answered in Compact mode) and
is GREEN now. The deterministic Gallery run produced 82 captures, byte-identical
across two runs. Against the pre-change baseline, 32 are unchanged and 50 are
refreshed: the page, wizard and content-dialog captures shift because those
layouts consume the default margins and spacing this mapping now owns, plus
the standalone checkbox/radio/slider grabs whose host rows reflowed and the
Collections tree/table grabs, which are captured in Compact and grew 531→539 px
as the smaller Compact margins gave the view more room. (An earlier alpha-only
local audit undercounted this; the CI artifacts' full-RGBA comparison is the
evidence of record.) The Qt 6.12.1 and Qt 6.8.3 capture sets are each
pixel-identical to the refreshed baselines (82/82 files, the six page-5 files
through the 6.8.3 overlay). The maintainer's visual approval of the refreshed
captures is still outstanding.

Status: source-audited; maintainer approval of the refreshed captures pending.

### Owned style hints (source-audited)

Qt hints that change a covered widget's behavior are answered explicitly instead
of inherited from the base style:

- `SH_TabBar_AllowWheelScrolling` = 0 (Qt 6.1+): WinUI TabView never changes tabs on
  the wheel (see the tab-strip mapping below). Qt 6.8/6.12 would otherwise switch
  tabs.
- `SH_ComboBox_UseNativePopup` = 0: the ComboBox popup is the style-owned WinUI
  flyout; a platform-native popup (macOS) would bypass the mapping.
- `SH_ScrollBar_ContextMenu` = 0: WinUI's ScrollBar template has no context
  flyout (`ScrollBar_themeresources.xaml`, manifest pin).
- `SH_Menu_Scrollable` = 1: `MenuFlyoutPresenter` wraps its items in a
  `ScrollViewer` with `VerticalScrollMode=Auto` and
  `VerticalScrollBarVisibility=Auto`
  (`MenuFlyout_themeresources.xaml`, manifest pin).
- `SH_Widget_Animation_Duration` = the Fluent normal motion token (250 ms) while
  animations are allowed, 0 otherwise. Generic Qt widget animations are not a
  WinUI template; the value comes from `manifest.json` `motion.normal_ms`.

Evidence: `baseStyleContract` pins each answer, and for the animation duration it
checks agreement with `SH_Widget_Animate` rather than restating the flag. Live
checks for the scrollbar and menu hints remain.

### Tab strip wheel (TabView)

Mapping: `QTabBar` → WinUI `TabView` tab strip (`TabView.cpp` /
`TabViewItem.cpp`, microsoft-ui-xaml commit `9f89c2da`). The strip is a
horizontal `ScrollViewer`, so the wheel scrolls it and never changes the selected
tab. The interaction controller consumes wheel events over a `QTabBar` and
clicks the strip's own ScrollLeft/ScrollRight buttons, which keeps Qt's
`makeVisible()` scrolling and accessibility intact; when the strip cannot
scroll, the event is left to Qt, whose tab switching is disabled by the hint
above (on Qt < 6.1, where the hint does not exist, the filter swallows the
event instead). Middle-click close follows `TabViewItem::OnPointerReleased`:
Qt emits `tabCloseRequested` for a middle release when `tabsClosable()` is set
from Qt 6.11 on, and the interaction filter provides the same emission on
older Qt so the behavior does not depend on the runtime version.
TabView creates no context menu of its own (applications supply the flyout), so
no right-click menu is synthesized.

Evidence: `tabStripWheelScrollsWithoutSwitching` asserts the pinned hint, the
presence and initial states of both scroll buttons, that wheel down scrolls
toward later tabs, wheel up scrolls back, and the current tab never changes. It
was RED with both halves of the fix removed (the base hint switched the current
tab and the strip did not scroll) and is GREEN with them. `middleClickRequestsTabClose`
sends an explicit press/release pair and guards the close emission on both the
Qt-provided (>= 6.11) and style-provided (< 6.11) paths.
Status: partial; a live WinUI pointer/wheel comparison remains.

### QDial (consistency extension)

Mapping: `QDial` has no WinUI control. The radial gauge idiom comes from
CommunityToolkit's `RadialGauge` (CommunityToolkit/Windows `a2fa47ad`, the pin
already used for SettingsControls), a Microsoft design-system control rather
than a core WinUI template. Qt keeps all behavior (pointer mapping, wrapping,
notch sizing, keyboard); QStyle owns the paint, subcontrol rects and hit
testing.

Pinned values (`components/RadialGauge`): MinAngle -150 / MaxAngle 150, a 300
degree sweep that matches QDial's non-wrapping span; ScaleWidth 12 (% of
radius), NeedleLength 58, NeedleWidth 5, TickLength 6, TickWidth 2, TickPadding
24. ScaleBrush is SubtleFillColorSecondary and TickBrush
TextFillColorTertiary. The needle and value arc use AccentFillColorDefault
instead of the gauge's display-only AccentFillColorTertiary because this is an
interactive range control and follows the Slider's value accent. No value
readout is drawn: QDial owns no text. QDial is not on the Compact Sizing page,
so the geometry is proportional and density-invariant.

Evidence: `winui3style_dial_unit` (`tests/tst_winui3dial.cpp`) is
Standard/Compact-parametrized for the subcontrol contracts (centered 92 px
ring, handle inside it at the 58% needle length, hit test handle-then-groove)
and pins the needle angle at minimum/middle/maximum (240/90/-60 degrees) with
accent ink on the needle; it also covers inverted appearance, tick ink only
when notches are visible, the wrapping seam, disabled accent compositing and a
crop contract (no ink on the outermost row or column: the ring is inset by half
its stroke). The Gallery Controls page exposes a dial in the "Progress and
values" group (`galleryExposesDial`). Status: source-audited; an invented
control has no official WinUI counterpart to compare against, so design
acceptance remains with the maintainer.

### QLCDNumber (palette/frame extension)

Mapping: `QLCDNumber` has no WinUI counterpart; the CommunityToolkit at the
pinned commit has no LCD or seven-segment control. It paints its own segments
(`qlcdnumber.cpp` `paintEvent`) from palette roles, so QStyle owns only its
palette and frame.

Design: `WindowText` is TextFillColorPrimary and both bevel tones
(`QPalette::Light`/`Dark`) fold into the inherited `Window` surface so the
legacy 3D edge reads flat. `CE_ShapedFrame` paints the Fluent control outline
(ControlStrokeColorDefault, ControlCornerRadius) instead of QFrame's default
`Box|Raised` bevel. The segment geometry stays QLCDNumber's own; WinUI's
numeric idiom is a TextBlock readout, not a segment display, so no template
parity is claimed.

Evidence: `winui3style_lcd_unit` checks that the readout palette follows Dark
and Light theme switches, that a pre-polish application palette is restored on
unpolish, and that the frame draws the pinned stroke on the edge with rounded,
hollow corners. It was RED with the palette branch removed (the custom
WindowText stayed) and is GREEN now. The Gallery Controls page exposes an
LCD readout beside the dial; the dark/light page-0-scrolled baselines are
refreshed for the added widget (full-RGBA comparison of the CI capture sets,
82/82 identical).
Status: source-audited.

## Issue #119 — text one pixel too low (2026-11-22)

Mapping: `QPushButton` → WinUI `Button`, `QComboBox` → `ComboBox` (closed
label), `QMenu` item → `MenuFlyoutItem`, `QLineEdit` → `TextBox`. These are the
direct mappings whose XAML template centres content vertically; the style owns
the paint path in each case.

Pinned source (`microsoft-ui-xaml` commit
`9f89c2da5a5502c263d9268fee224697c47ecb6e`; URLs in
`docs/winui-2.4/manifest.json`, values mirrored in `manifest.json.geometry`):
`Button_themeresources.xaml` `ButtonPadding = 11,5,11,6`;
`TextBox_themeresources_perf2026.xaml` `TextControlThemePadding = 10,5,10,6`;
`ComboBox_themeresources.xaml` `ComboBoxPadding = 12,5,0,7` and
`ComboBoxItemThemePadding = 11,5,11,7`;
`MenuFlyout_themeresources.xaml` `MenuFlyoutItemThemePadding = 11,8,11,9`
(Narrow `11,4,11,5`); `TabView_themeresources.xaml`
`TabViewSelectedItemHeaderPadding = 9,3,5,4` versus the unselected
`8,3,4,3`/`8,3,8,3`. In every case the content presenter centres its content
inside the padded box, so the text centre is **half a device pixel above** the
geometric centre. Qt's integer sub-element rects round that to one logical
pixel. The project already encoded this for editors (`SE_LineEditContents` =
`10,5,-6,-6`), but the button content rect was symmetric (`8,4,-8,-4`) and the
combo-label and menu-item text rects spanned the full control rect: all three
painted their text one row too low.

Defect mechanism measured on the local Qt 6.12 offscreen raster: a 160x32
`QPushButton` labelled "Standard" painted its first ink row at y=12 with the
symmetric content rect; after applying the pinned one-pixel upward content
offset it paints at y=11 (ink centroid 17.99 → 16.99). The same one-row shift
applies at 24 px. This is the offset the issue screenshot shows between the
official Gallery button and the local one.

Fix: `src/lib/winui3tokens_p.h` owns the pinned padding pair and the derived
`WinuiVerticalContentCenterOffset = 1`. `SE_PushButtonContents` translates its
established symmetric box by that offset, `CE_ComboBoxLabel` translates the
edit-field slot before text/icon paint, and `CE_MenuItem` translates its label
and accelerator rects. No QSS, no new widget, no per-widget paint override.

Audit of the remaining text-bearing mappings (pinned values above):
`CheckBox` (`8,5,0,0`) and `RadioButton` (`8,6,0,0`) set
`VerticalContentAlignment="Top"`, so they are intentionally **not** centred and
get no offset; `ListViewItem` uses `16,0,12,0` (symmetric vertical), so no
offset; `TabView` only the selected header carries the 3/4 asymmetry and its
Qt tab label has state-dependent geometry, so it is left for a separate mapped
change rather than guessed here; `ToolButton`/AppBarButton uses a different
icon+label composition (`AppBarButtonOverflowTextLabelPadding = 0,5,0,8` is the
overflow menu label, not the toolbar button), so no change. This is an audit
result, not an unearned "verified" claim for those controls.

Tests: `pushButtonLabelUsesWinuiVerticalPadding` (buttons suite, Standard and
Compact densities, 32/24 px) pairs the content-rect `QCOMPARE` with a
rendered-ink comparison against a symmetric reference drawn in the same test;
`winui3style_textvertical` adds the pinned-pair/token assertion, the editor
`SE_LineEditContents` asymmetry guard, and the same ink-versus-reference
comparison for the closed combo label and menu item. Each new test was confirmed
RED with the one-pixel translation removed (geometry and ink both fail), then
GREEN after restoring it.

Status: fixed 2026-11-22 for local rendering. The deterministic matrix was
recaptured with the rebuilt style and approved in both gates: 82 byte-identical
files on Qt 6.12 (`tests/baselines/gallery`) and the six Qt 6.8.3-specific frames
in `tests/baselines/gallery-qt/6.8.3`, with two fresh runs byte-identical in
each gate. Isolating the old and new style plugins confirms the only visual
change is the intended text-ink shift (button x12..67 y11..22, combo x12..87,
menu rows). A native Windows side-by-side replay of the exact issue input
sequence is still outstanding, so this row stays **partial**, not verified.

## Issue #112 — title / body-strong typography (2026-11-22)

Mapping: a `QLabel` page heading (Gallery `setHeadingFont`) and the
`WinUI3::SettingsCard` title label map to WinUI `TitleTextBlockStyle` and
`BodyStrongTextBlockStyle` respectively. The Gallery label is a semantic
extension (plain Qt widget, size baked in by the demo); the SettingsCard title is
already a style-owned widget child, so its font belongs to the style. Both roles
use the **generic** variable family, never the `Text` named instance.

Pinned source (`microsoft-ui-xaml` commit
`9f89c2da5a5502c263d9268fee224697c47ecb6e`,
`controls/dev/CommonStyles/TextBlock_themeresources.xaml`):
`TitleTextBlockFontSize = 28`; `SubtitleTextBlockFontSize = 20`;
`BodyTextBlockFontSize = 14`; `BaseTextBlockStyle` sets
`FontFamily="XamlAutoFontFamily"`, `FontWeight="SemiBold"` (600) and the 14 px
body size; `TitleTextBlockStyle` and `BodyStrongTextBlockStyle` are both
`BasedOn` that base style and override **only** `FontSize` (28 for Title, 14 for
BodyStrong) plus `OpticalMarginAlignment`. Family and weight are inherited, so a
title is 28 px Semibold of the generic variable family, and a body-strong label
is 14 px Semibold of the same family. Microsoft's pinned
[Typography in Windows](https://learn.microsoft.com/windows/apps/design/signature-experiences/typography)
states that XAML common controls select Segoe UI Variable by default and that
its optical-size axis tracks the requested size: at 28 px that yields the wider,
lighter Display outlines the official Gallery shows, while 14 px yields the
Text outlines.

Defect mechanism: `Style::polish(QApplication*)` installs `Segoe UI Variable
Text` as the Qt 6 application family. That named instance has no Semibold face,
so `setWeight(QFont::DemiBold)` resolves to **Bold** (`QFontInfo::exactMatch() ==
false`); the 28 px heading also keeps the 14 px Text optical size. A font probe
against the pinned Qt 6.12 runtime measured `QFont("Segoe UI Variable Text",
600)` → `Segoe UI Variable Text/Bold` (width 107, not exact), while
`QFont("Segoe UI Variable", 600)` → `Segoe UI Variable/Semibold` (exact), and the
latter's optical size follows the pixel size. The fix selects the generic family
and weight 600 for both roles, with the `opsz` axis pinned to the pixel size on
Qt ≥ 6.7; Qt 5 and hosts without the variable family keep the documented
`Segoe UI` fallback.

Status: fixed 2026-11-22 — `winuiTypographyFontContract` pins the resolved
family, exact Semibold weight, pixel size and optical-size axis for both roles
and RED-checks the old Text+DemiBold recipe (removing only the family promotion
makes it fail with `Segoe UI Variable Text` instead of `Segoe UI Variable`).
The promotion is deliberately gated on the real variable font being installed:
hosts without `Segoe UI Variable` keep the application font untouched, so their
approved rasters are unchanged (Windows Server / CI images have no optical-axis
face and cannot reproduce the pinned outlines). On a host with the font, the
82-frame deterministic matrix is byte-identical across two runs with the 40
typography-affected PNGs refreshed; all 54 non-native unit/contract tests and
all 24 DPI reruns pass. A native Windows Gallery replay of the Settings page
after the fix measured the "Settings" title ink at 102 px, matching the pinned
official Gallery crop, where the reported build measured 106 px. The full
interactive light/dark side-by-side against the official Gallery is still
outstanding, so this row stays **partial**, not verified.

## Issue #69 — standard pixmap icon audit surface (2026-11-15)

Mapping: `QStyle::standardIcon` is the style's public answer for Qt's
`QStyle::StandardPixmap` vocabulary. A covered enumerator must resolve to one of
`WinUI3::Icon`'s Fluent glyphs; the base style stays only as the documented
fallback for pixmaps that have no Fluent counterpart yet (the same policy as the
issue #22 icon-font fallback row). The Gallery "Icons" page renders the whole
enumeration at 24 px through the active style and sorts each cell by what the
style actually answered: "Fluent glyphs" when the returned `QIcon` carries the
reserved `winui3-fluent-icon:` engine name, "Base style fallback" when it does
not, and "No glyph" when neither the style nor its base style has artwork for
that ancestor-dependent pixmap. Each cell now shows two rasters side by side:
a Qt reference style answer on the left and the active style's answer on the
right, separated by an arrow. The reference is Qt's official `windows11` plugin
where available, and Qt's own `Fusion` default style elsewhere (the plugin is
Windows-only) — both created through `QStyleFactory`, so the page reads only
plain Qt API and never links the style library. When the reference style has no
artwork for a slot, the left cell shows the same explicit no-glyph mark.
Sorting, grouping and the count note still describe only the active (right)
style. `tst_winui3galleryicons`'s
`galleryIconsPageListsEveryStandardPixmap` pins one cell per enumerator plus the
group/artwork agreement, one reference label per enumerator on every platform,
the palette refresh and the style-swap rebuild. All enabled-page snapshot
captures remain as well.

Glyph reference: [Segoe Fluent Icons font (Microsoft Learn, v1.56)](https://learn.microsoft.com/en-us/windows/apps/design/iconography/segoe-fluent-icons-font)
is the pinned source for the code points used by `WinUI3::Icon`: closed folder
E8B7 / open folder E838 / NewFolder E8F4, ChevronLeft E76B / ChevronRight E76C
(arrows, command link and file-dialog back), previous E892 / next E893 / rewind
EB9E / fast-forward EB9D, volume E767 / mute E74F, minimize E921 / maximize E922,
title-bar close E8BB (ChromeClose) / restore E923, system menu EDE3 (ButtonMenu),
critical error EA39 (ErrorBadge), help EA6B (GetHelpApp), shield EA18, desktop
monitor E7FB (DeviceMonitorNoPic) / TV monitor E7F4 (TVMonitor), optical drive
E958, hard drive EDA2, mapped/network drive E8CE (MapDrive), the title-bar
shade/unshade pair F090 (CaretSolidUp) / F08E (CaretSolidDown), file-dialog
grid F0E2 (GridView), circled question mark E9CE (Unknown) and open file E8E5
(OpenFile), all PUA and present in the pinned Segoe icon fonts.
Delete E74D (trash) is the exact dialog Discard
counterpart: Qt's Windows reference draws the same trash mark, so the pairing
is not a lookalike. On hosts without Segoe, MapDrive, TVMonitor, and Unknown use tintable vector
fallbacks. The other added glyphs use Unicode fallbacks.

Status: partial — 67 `QStyle::StandardPixmap` values now resolve to an **exact**
Fluent counterpart; the rest stay on the base style. Pairing rules: a lookalike
is not a pairing. Folder and open folder are E8B7 and E838; dialog Cancel E711
and title-bar ChromeClose E8BB are separate glyphs; back/forward, skip/seek and
volume/mute are separate glyphs. `SP_DialogDiscardButton` shares Delete E74D
with `SP_TrashIcon`: both slots draw the same trash mark in the Windows reference.
`SP_DriveNetIcon` is MapDrive E8CE, distinct from the local HardDrive EDA2.
`SP_TitleBarShadeButton` / `SP_TitleBarUnshadeButton` are the matched pair
CaretSolidUp F090 / CaretSolidDown F08E used by the Windows shade/unshade
controls. `SP_FileDialogListView` is GridView F0E2 (four-tile grid), replacing
its earlier List pairing: the Windows reference pairs this slot by artwork,
while ContentsView/DetailedView keep the List E8FD mark.
`SP_ComputerIcon` is TVMonitor E7F4 (monitor with stand), replacing its earlier
DeviceMonitorNoPic pairing; `SP_DesktopIcon` keeps E7FB because the Windows
reference draws a distinct flatter mark for that slot.
`SP_MessageBoxQuestion` is the circled question mark Unknown E9CE (Help E897 is
a bare ? and does not match the reference); `SP_TitleBarContextHelpButton`
keeps E897 because its reference is bare too. `SP_FileLinkIcon` is OpenFile E8E5
(file with arrow), distinct from the plain Document E7C3 of `SP_FileIcon`.
`SP_DialogCloseButton`, `SP_DialogNoButton`, `SP_TabCloseButton` and
`SP_LineEditClearButton` deliberately share Clear E894: the Windows reference
draws the same outlined X for all four. Dialog Cancel and dock close keep
Close E711, and title-bar close keeps ChromeClose E8BB.
`SP_DirLinkIcon`, the floppy drive and the dialog
*ToAll* variants have no exact Fluent counterpart in the pinned set and are
deliberately left on the base style.
`SP_CustomBase` is a sentinel and is asserted to stay unmapped.

Mechanism evidence: `trailingGlyphsRenderInk` (RED before the fix —
`Icon::Accept`/`Icon::ReturnKey` fell past the old icon-count constant and came
back as the shared empty `QIcon`, which made the old cacheKey comparison pass
vacuously) and the data-driven `mappedStandardPixmaps` proof, which asserts the
exact `winui3-fluent-icon:<n>` engine name and rendered ink for every mapping
the style actually claims, rather than merely checking that a cell is non-empty.

## Issue #57 — TextBox / NumberBox resting elevation border (2026-11-14)

Mapping: `QLineEdit` is a direct TextBox mapping. `QSpinBox` / `QDoubleSpinBox`
map to NumberBox's `InputBox` (`NumberBoxTextBoxStyle`, based on
`DefaultTextBoxStyle`); stacked step buttons remain a Qt consistency extension.
The owner paints the whole NumberBox frame; its child editor paints no frame.
Existing step rectangles, z-order, hit testing and focus ownership stay unchanged.

Pinned source: `microsoft-ui-xaml` commit
`9f89c2da5a5502c263d9268fee224697c47ecb6e`,
`controls/dev/CommonStyles/TextBox_themeresources_perf2026.xaml` and
`Common_themeresources_any.xaml`, plus `controls/dev/NumberBox/NumberBox.xaml`.
Normal and PointerOver use `TextControlElevationBorderBrush`: an absolute
2 DIP gradient reflected vertically, strong at offset 0.5 and default at 1.0.
The bottom 1 DIP therefore uses `ControlStrongStrokeColorDefault`
(`#72000000` Light / `#8BFFFFFF` Dark), not the generic control secondary stroke.
The remaining border uses `ControlStrokeColorDefault`; Disabled uses that
uniform brush. The apparent thicker resting edge comes from contrast, not a
new 2 DIP underline. Unfocused borders now use the pinned 1 DIP logical
thickness (2 physical pixels at 200%), rather than the old cosmetic 1 device
pixel stroke. Focus retains its entire existing surface and accent paint path;
this repair does not claim to correct the pre-existing focused brush or clip.
`QTimeEdit` and `QDateTimeEdit` without a calendar popup inherit this NumberBox
frame. Calendar-popup date editors use the unchanged ComboBox path.

Status: partial — issue #57 resting border evidence reopened and repaired.
Native local Gallery reproduction and repaired replay passed in Light/Dark
and Standard/Compact. The new RED mechanism regression now passes all 384
rows; all 460 editor checks pass. Independent review confirmed the pinned
source mapping, unchanged generic controls, and pixel-identical focused
output against main. The applicable 67-test suite passed twice; the static
package test still fails identically on main in unrelated SettingsCard code.
Authentic Windows CI candidates passed review: all changed pixels stay on
editor strokes, and the other 32 images remain byte-identical. The refresh
changes 36 approved PNGs; current-head Windows CI remains pending. Official
Windows Gallery side-by-side and native compositor validation remain
outstanding. See `validation/issue57/` for captures and snapshot provenance.

## Issue #22 — icon-font fallback mapping (2026-10-29)

Mapping: `WinUI3::Icon` is the style's shared Fluent icon vocabulary, rendered
through `QIconEngine` and consumed by the existing QStyle paint paths (including
ComboBox arrows, button/menu indicators, dock close, and dialog actions). On
Windows with Segoe Fluent Icons or Segoe MDL2 Assets installed, keep the
existing Segoe private-use glyphs unchanged. When neither font exists, simple
directional/mark glyphs (chevrons, arrows, check, close/cross) use small
normalized vector paths painted by the shared icon engine; semantically richer
symbols (folder, document, settings, search, and similar) use Unicode from the
application/system font as a best-effort fallback. Menu submenu chevrons must
use the same fallback policy. This is a platform fallback, not a claim that
Unicode or these paths reproduce the full Segoe artwork. Linux/macOS live
rendering evidence and pinned per-glyph Segoe reference geometry remain
required before this row can be called verified.

Evidence plan: force the no-Segoe route deterministically in icon-engine tests;
assert glyph classification, nonempty raster output and geometry bounds at
multiple sizes/DPRs, with direction-sensitive arrow/chevron output and the
existing Segoe path unchanged when available. Also exercise the standalone menu
chevron and style consumers. Live Gallery reproduction on Linux is not
available from this Windows session; keep the issue/coverage status partial
until Linux rendering is reviewed.
## Issue #28 follow-up — control fill palette roles (2026-10-29)

Mapping: checked `QCheckBox` and default `QPushButton` surfaces use the WinUI
accent fill. On Qt 6.6+, the palette has separate `Highlight` and `Accent`
roles; the reporter's proxy overrides only `Highlight`. The application palette
now carries that proxy override into `Accent` only when the proxy left Accent at
the style's standard value. An explicit proxy Accent override remains
authoritative. No control mapping or official template claim changes.

Mechanism evidence: `proxyStylePolishTintReachesCheckboxAndDefaultButton` checks
the accent token and rendered fill for a checked checkbox and default button.
With the propagation removed, `winui3style_apppalette_unit` fails; with it, the
suite passes. Native Gallery/live WinUI comparison remains outstanding, so this
does not promote either control's status to Verified.
## Issue #28 — wrapped-style palette overrides (2026-10-29)

Mapping: Qt's `QStyle::polish(QPalette &)` is the contract a style uses to
rewrite the application palette, and a `QProxyStyle` wrapping `WinUI3::Style`
uses that hook to tint `QPalette::Highlight` / `HighlightedText`. WinUI's
selection accent is `SystemAccentColor`, which the style sources from
`QPalette::Highlight` (`Tokens::selectionAccent`) and paints as the 3 px
item-view selection pill. A wrapper's tint therefore has to survive the style
install and every later theme/accent refresh.

Defect: `Style::polish(QApplication *)` installed the bare `standardPalette()`,
discarding the palette the wrapper had just polished; `refreshApplicationAppearance()`
did the same on each theme/accent change. The style now routes the standard
palette through the application style's own `polish` hook before installing it
(`polishedApplicationPalette`), so the outermost style in the chain — including
a wrapper — decides the final palette. Without a wrapper this is a no-op, since
`Style::polish(QPalette &)` returns `standardPalette()`.

Evidence: `proxyStylePolishTintReachesApplicationPalette`,
`proxyStylePolishTintReachesSelectionMarker` and
`proxyStylePolishTintSurvivesThemeAndAccentRefresh` reproduce the lost tint
against the reporter's proxy (application palette kept the WinUI accent
`#696cc8` instead of the `#ffc107` tint) and pass GREEN after the fix, each
paired with a `Tokens::selectionAccent` assertion on the same palette. The
direct-palette variants `applicationHighlightOverrideDrivesTokens` /
`applicationHighlightOverrideDrivesSelectionMarker` keep the plain-style path
covered. Live Gallery comparison with the reporter's own proxy remains.

## Issue #43 — dock title button trailing inset (2026-11-01)

Mapping: no Qt→WinUI control mapping changes. `QDockWidget` keeps the Fluent
card dock title it already had; what changes is the *placement* of the title
row and its glyphs and the hint behind their paint. Qt's `QCommonStyle` docks a
`SE_DockWidgetCloseButton` / `SE_DockWidgetFloatButton` slot flush against the
end of the dock title area (its `PM_DockWidgetTitleBarButtonMargin` only pads
the icon inside the slot, so the trailing gap stays 1 px — the reported "no
gap" defect), starts `SE_DockWidgetTitleBarText` flush against the *leading*
edge, and `SH_DockWidget_ButtonsHaveFrame` returning 1 makes
`QDockWidgetTitleButton` draw a stock `PE_PanelButtonTool` frame around each
glyph. The style now implements all three: the hint returns 0 (flat glyphs, no
frame), `subElementRect` pulls the button stack in so its outermost edge sits
8 px inside the title area, and the text row begins 8 px in from that same
edge. Eight pixels is the content inset `PM_DockWidgetTitleMargin` already
gives the title text and the value pinned in `docs/winui-2.4/observations.md`
("dock titles use the translucent layer fill, semibold body typography, and
the same 8 px content inset as other Fluent surfaces"); the reporter chose it
from a 0/2/4/6/8 live comparison. The text row only *trims* at its trailing
end — translating it as well dragged the text off the leading inset, which is
what read as a truncated title. Base slot sizes, the 1 px gutter between the
float and close buttons, their shared centre line and vertical-title-bar
transposition are preserved, and the RTL mirror keeps both insets on the
leading edge.

Two glyph defects sat behind the same report. `QDockWidgetTitleButton` sizes
its mark from `PM_SmallIconSize`, which the style answers with the 16 px
toolbar value, so the mark filled the 20 px slot edge to edge; a per-widget
`PM_SmallIconSize` answer of 12 px for `QDockWidgetTitleButton` (the same
`inherits()` seam `winui3buttons_p.cpp` uses for the calendar title row) gives
the 12 px mark Fluent's other 20 px command surfaces carry and makes
`QDockWidgetTitleButton::sizeHint()` agree with the slot it is laid out in.
`SP_TitleBarNormalButton` was unmapped, so the float slot fell through to the
base Windows style's restore pixmap — filled faces and 2 px strokes that
weighed 2.15× the close cross's ink. It now maps to the new
`WinUI3::Icon::Restore` (`Segoe Fluent` ChromeRestore `0xE923`, appended after
`Warning` so no existing enumerator index or engine name moves; vector and
Unicode fallbacks are two thin outline windows).

Mechanism evidence: `WinUI3DockTitlesTest::dockTitleButtonsStayFlatAndInset`
(moved out of `tst_winui3menus.cpp` so that file stays under the 60 KB
ratchet) reproduces the defect RED — with the style fix reverted, the hint
query answered 1 and the close button's right edge sat 1 px inside the title
area instead of 8; with the trailing pull translating instead of trimming, the
title row started 1 px inside the leading edge instead of 8 — and passes
GREEN, Standard- and Compact-parametrized. It also asserts the 12 px
`PM_SmallIconSize` answer, that each button's `sizeHint()` equals its slot,
that the float mark is a Fluent icon, and that its ink stays within 1.5× the
close cross's. `winui3style_snapshot_matrix` needed the two dock-page captures
regenerated (`light/dark-page-3-scrolled.png`); the changed bounding box is
`x 880..1118, y 494..514` — the dock title row only — and the rest of the
70-file matrix is byte-identical. The maintainer's live pass through the
Gallery on 2026-11-02 — docked, floating, tabbed, RTL and vertical title bars —
confirmed the title row inset, the button inset, the 12 px glyphs and the thin
float mark, so this row is Verified.

## Integration review — 2026-10-11

For editable `QAbstractItemView` navigation rows, navigation styling owns painting and row size; the application's item delegate owns the editor and model commit (#199).

NavigationView's existing runtime-theme/backdrop mapping is reopened for
Dark/System → Mica ON → Compact → scroll → Mica OFF → Light. Live A/B on
the unmodified remote SHA `a96b4a8` and the integration build, both Qt 6.8.3,
shows white navigation ink left on a light shell. The Gallery mechanism test
`galleryNavigationPaletteFollowsThemeAfterMicaDisable` is RED on lost palette
ownership with either DLL: style palette writes and parent re-resolution leave
stale child snapshots that are mistaken for application overrides. Both paths
reuse `setBackdropPalette` to preserve ownership snapshots; application palette
overrides and the NavigationView inheritance/lifecycle assertions remain intact.

The user approved the branch's rendering on 2026-10-11 (their Gallery used
Qt 6.11.1), initially excluding the four Light/Dark, Standard/Compact ComboBox
popup captures. After review they explicitly retained the accent marker alone
at rest and the background pill on pointer-hover/keyboard traversal. The
rebuilt native Qt 6.11.1 Gallery shows the pill on pointer-hover and the new
keyboard-current row after Down. The four references now record the approved
rest state, not a permanent selected-row background. All 70 offscreen frames
from the pure remote SHA and the integration build were pixel-identical under
official Qt 6.8.3; the Qt 6.11.1 integration captures are also pixel-identical,
including the four newly enumerated Palette Lab captures. The matrix remains
strict (RGB and alpha); neither tolerances nor assertions were relaxed.

Calendar capture state is pinned to the approved 2026-10-11 fixture. The
midnight rollover to October 12 reproduced a 1,712-pixel selection change,
not a QStyle rendering change. `gallerySnapshotPinsAndRestoresCalendarDate`
is RED before pinning and checks the fixed capture selection plus restoration
of the live selected date and displayed month. Mapping and rendering stay intact.

The existing Top-level backdrop / Mica lifecycle mapping is reopened for
reparenting while active. `reparentedBackdropSurfacesRestore` reproduces the
lost palette/viewport attributes in both directions (bare ↔ opaque card),
Light/Dark × Standard/Compact, and checks disable with and without a resync.
Restoration follows saved state rather than current ancestry. No token values
or Qt→WinUI mappings change; live compositor evidence remains required.

The existing ComboBox mapping also covers `comboPopupOuterGeometry`: 16
theme/density/count/selection cases, three opens each. RED shows an 8 px resize
after Show. DropdownContentMargin is now installed before Qt sizes and places
the container; the Show-time row loop, resize and scroll-range override are
removed. All row, inset, viewport and first-Show assertions remain intact.

The existing QMenu → MenuFlyout mapping is reopened for Wayland surface
clipping (#27): Qt Wayland uses QWidget masks for input/opaque regions, not
rendered-pixel clipping. The opaque fallback fills the rectangular popup under
its rounded border; a Wayland-only alpha surface must paint the rounded shape
with transparent exterior. First-open height still requires live-compositor
first/second-open geometry evidence and is not claimed fixed.

Border compositing repair (2026-11-14, live dark-mode report): every
`controlSurface`/`editorSurface` resting, hover, disabled and focused frame
previously blended its translucent stroke over the control fill; XAML `Border`
insets the background inside the border ring so the stroke composites over the
parent surface. The fill is now inset by the stroke extent (1 DIP editor
brush, 1 device pixel cosmetic brush). Pinned stroke tokens are unchanged.
The cosmetic inset follows the painter's device transform so zoomed views
keep the fill against the same one-pixel border.
`editorElevationBorder` asserts stroke-over-surface rings and
`buttonBorderCompositesOverParentSurface` the same button contract; the
50-PNG Windows snapshot refresh is thin-band audited (all deltas <=2 px border
rings) in `docs/validation/issue57/approval-review.md`. Rows below keep their
status; the deterministic matrix is refreshed, official live comparison
remains outstanding for every affected surface.

Status meanings are defined in `METHODOLOGY.md`. `Verified` requires live mouse,
keyboard, theme, and motion evidence. Automated tests alone can raise a row only
to `source-audited`; missing evidence remains explicit in the last column.

| Qt widget / variant | WinUI mapping | Mapping kind | Current status | Required state evidence |
|---|---|---|---|---|
| `QPushButton` | Button; Qt `flat=true` selects the transparent flat-button visual unless an explicit `winuiControlRole` overrides it | Direct + Qt semantic variant | source-audited; #30 flat-property contract added | direct panel/label ownership, icon/text, menu reserve, rest/hover/down/disabled, mouse/keyboard focus and default/accent are under contract; `flatPushButtonUsesFlatVisual` checks no resting fill/stroke and a visible hover overlay in Light/Dark; default template remains 32 px while explicit large fonts grow the size hint (`largeFontControlSizing`); label text paints grayscale AA (`paintGrayscaleText`, `QFont::NoSubpixelAntialias`) matching WinUI neutral coverage — measured live 2026-09-10 Accent dark (ours ClearType fringes #bd855d/#4c85e8 vs official #8685a5/#4e4d60 neutrals); guard `buttonTextAntialiasesGrayscale`; custom `QPalette::ButtonText` on enabled standard buttons and pictograms was approved, while disabled text retains the WinUI disabled token (`buttonTextPaletteRoleIsHonored`, RED→GREEN Light/Dark); live WinUI comparison remains |
| `QCommandLinkButton` | Command-link composition | Consistency extension | Verified 2026-11-06 - live Gallery pass on the Dialogs page (enabled link keeps its title/description stationary on press, disabled link inert); pressed-content regression fixed 2026-10-02 (`commandLinkPressKeepsContentPosition`) and guarded on the real Gallery instance 2026-11-05 | 160×64 minimum, title/description ownership, enabled/disabled surface and native activation are covered. The composition derives from the pinned Button template in `winui-2.4/manifest.json`; content stays stationary on press, like neighboring Fluent buttons, rather than inheriting Qt's 2 px translation (`commandLinkPressKeepsContentPosition`, Light/Dark × Standard/Compact). The same mechanism is now read back from the Gallery's own command link (`galleryProbeKeepsCardFillOverComposited`: `PM_ButtonShiftHorizontal`/`Vertical` = 0 with the press surface changing and the rect unchanged; RED without the override: 2). Disabled Standard/command-link buttons inside an opaque card under a live backdrop rebuild the Active-group veiled card tone (`cardRefillTone`, never a forced-178 veil — the 2026-10-08 dark-Mica slab defect where Disabled Base white@8 was forced to white@178; `disabledInCardButtonKeepsCardToneOverComposited`, RED→GREEN Light/Dark × Standard/Compact). Live pointer/focus comparison remains; this is a Qt consistency extension, not an official WinUI CommandLink template. |
| checkable `QPushButton` | ToggleButton | Direct | source-audited | direct off/on surface, hover/down, disabled-on and focus paths are captured; live comparison remains |
| `QToolButton` / toolbar | AppBarButton / CommandBar | Direct; Qt `autoRaise=true` paints a no-chrome-at-rest surface and the normal Standard frame while hovered | source-audited; autoRaise contract added | direct label painting, icon/text layouts, toggle, split-menu partition/hit test, dropdown glyph, hover/down and separator are covered; issue #263 verified the pinned AppBarButton label-on-right insets (TextLabelOnRightMargin 8,16,12,10 and ContentViewboxMargin 12,16,0,10) but they belong to a 56 px CommandBar button and do not transfer to a short toolbar button: applying their 16/10 asymmetry pushed "Instant popup" too low, so TextBesideIcon stays vertically centred (toolButtonBesideIconStaysCentered); the stacked TextUnderIcon group is centred as one block instead of pinning the icon to the top (toolButtonUnderIconStackIsCentered, RED before) autoRaise rest has no fill/stroke, hover shows the normal resting frame of a non-autoRaise button and press its pressed surface (`autoRaiseToolButtonUsesFlatVisual`, Light/Dark), while Qt's non-QToolButton dock title buttons (which also set `State_AutoRaise`) keep the dock chrome; checked toolbar toggles (issue #244) map their selected surface to the NavigationView selected-item ramp (`subtleHover` at rest, `subtlePressed` while pointed) and carry the selection with the SelectionIndicator accent pill rotated for the horizontal row, compressing to 62.5% of its long axis with the animated press progress exactly like the combo popup's selection marker (`toolbarToggleCheckedUsesQuietFillWithAccentPill`, Light/Dark); the marker's thin axis is snapped to whole device pixels so the 3 px capsule keeps three fully covered rows and soft 1.5 px ends instead of four half-covered rows (`toolbarTogglePillHasThreeCrispRows`, RED at a 37% row before the fix); re-clicking an already checked toggle compresses AND releases the marker over the same 167 ms as reselecting a combo popup item (`toolbarTogglePressUsesComboPopupDuration` and `toolbarToggleReleaseUsesComboPopupDuration`, RED at instant press / 83 ms release before the pulse-path fixes); an unchecked button keeps the synchronous pulse so fast clicks stay observable. `toolbarToggleReleaseHonorsMotionEffectsOff` pins the instant, animation-free settle when the Gallery motion toggle or `WINUI3STYLE_DISABLE_ANIMATIONS` is off; `buttonTextPaletteRoleIsHonored` covers custom `QPalette::ButtonText` for enabled text-only tool buttons and preserves the WinUI disabled text token (RED→GREEN Light/Dark); live overflow comparison remains |
| `QToolTip` / tooltip label | ToolTip | Direct | fixed 2026-11-22 — #59 dark border cleared via DWM border attribute; tooltip outline now shares the Button `controlSurface` gradient; Windows live re-check remains | Issue #59 reports a darker border than the official Gallery. Live Gallery review found the tooltip outline identical to a Button's, so it now uses the same `controlSurface` primitive with `t.stroke` / `t.strokeSecondary`; no tooltip-only stroke or shadow token remains. Root cause found 2026-11-22: `applyTooltipRoundedCorners` granted the DWM corner preference but never touched `DWMWA_BORDER_COLOR` (34), so the compositor kept drawing its own opaque ~1 px system border over the pinned stroke — the dark ring (~#ADB4B0 measured on the issue capture, far darker than alpha-15-over-#F9F9F9 ≈ #EAEBEC) the issue shows. Fix: when a corner preference is granted, the border attribute is set to `DWMWA_COLOR_NONE`, leaving the painted token as the only border and the composited shadow intact (granted preferences are read back; border colour is not a preference, so no read-back there). Follow-up 2026-11-22: the tooltip outline is the Button outline — `PE_PanelTipLabel` calls `controlSurface` with the pinned `ControlElevationBorderBrush` gradient tokens (`t.stroke` at the top, `t.strokeSecondary` at the bottom), so there is no tooltip-only stroke and zero shading inside the card. `tooltipSurfaceCoversWindowRect` asserts the top/bottom/side tones match that shared gradient and that both fill rows just inside the bottom stay clean (RED with any upward shadow ramp). The supplied issue image shows the official reference only; the Windows live check of the cleared border is still pending — earlier live evidence below is historical, not renewed verification. `PE_PanelTipLabel` paints the card over the whole window rect, with the stroke on the edge, and the window takes the native corner road (`DWMWCP_ROUNDSMALL` read back, `applyTooltipRoundedCorners`; region only when the attribute is unavailable) instead of a Win32 region — the region was a hard staircase and lost the composited shadow. `tooltipSurfaceCoversWindowRect` asserts full coverage plus stroke-on-edge and fill-just-inside, Light/Dark, RED→GREEN. `applicationTooltipPaletteRestoration` covers the static palette's application ownership on style removal, theme refresh and explicit runtime override. Pinned to `ToolTip_themeresources.xaml` `DefaultToolTipStyle` at the manifest pin (acrylic fallback fill `#2C2C2C`/`#F9F9F9`, `SurfaceStrokeColorFlyoutBrush` 1 px, padding `9,6,9,8`, 12 px content, `MaxWidth` 320, 4 px `ControlCornerRadius`); the Resize path now takes the same native-corner road as Show (a reused tip used to get the region back), Qt's symmetric margin, legacy `QLabel::margin()` and missing width cap are re-laid out to the template on Show and on every resize, `QToolTip::setFont` carries the 12 px size, and the re-laid tip is kept inside the screen's available geometry. `tooltipLabelFollowsTemplateMetrics` asserts those metrics (margins, indent, font, height, ink insets, wrap to the smaller of 320 px and the screen work area on Qt's Show-less reuse path), `applicationTooltipFontRestoration` covers the tooltip font's application ownership, and the native `tooltipLifecycleAndReuse` drives the lifecycle through `QToolTip` (a test session has no foreground desktop for a real hover): a longer text reuses the HWND with `regionType 0` and the DWM corner still granted, the Leave that ends a hover dismisses on the 300 ms grace timer, a click dismisses immediately, an explicit display time expires, and a tip at the screen corner stays inside the available geometry. Qt 6.12 has no Escape handler for tooltips, so no Escape dismissal is claimed. The composited DWM shadow (unavailable to this session's capture path) was judged live on 2026-11-03 over the Gallery's four tooltip targets — theme combo, density combo, float dock button and auto-suggest field — together with the border weight/colour and the 12 px layout; the surface was accepted. |
| `QLineEdit` | TextBox | Direct | partial — issue #57 resting elevation border reopened and repaired; official Windows comparison remains; clear-button geometry reopened and fixed 2026-11-13; issue #256: the field now rebuilds the card veil before laying the fill, matching the pinned `TextControlBackground` (`ControlFillColorDefaultBrush`) recipe of `NumberBox.xaml` and `CC_SpinBox` (`textBoxAndNumberBoxShareCardBackdropOverComposited`, RED before); pinned 26×24 Standard / 26×16 Compact surface and 12 px centered glyph guarded by `clearButtonDensityGeometry` (Light/Dark, LTR/RTL, 100–200% raster scale, trailing actions and runtime density switches); local native Qt rest/hover/held press/release checked in both themes/densities at DPR 1 with matching rebuilt DLLs; pinned official comparison remains | discrete hover/focus, 10/5/6/6 padding, focused 1/1/1/2 border, Clear glyph, disabled palette, read-only input/clear suppression and selection covered by offscreen contracts; default Standard/Compact heights remain 32/24 px while large fonts grow the hint (`largeFontControlSizing`); `runtimeExplicitPaletteOwnership` protects an application palette installed after polish across theme changes and unpolish while an inherited peer still follows the theme; the keyboard focus ring is asserted by `textBoxStateMatrix` (accent underline pixels plus `_winui_focus_visible`) because the former gallery state capture carried the text caret, whose ink is Qt-version dependent and so cannot back a pixel-exact baseline; native light/dark mouse and keyboard comparison remains |
| `QTextEdit` / `QPlainTextEdit` | RichEditBox | Direct | source-audited | discrete rest/hover/focus surface, 2 px accent focus edge, text selection and scrolling tested; live disabled, read-only and dark keyboard pass remain |
| `QComboBox` | ComboBox | Direct | source-audited | closed states, popup, selected pill, row hover/down, dismissal; editable variants keep the stock `QLineEdit` for focus/accessibility and route editor press/release plus arrow-only hover through the `CC_ComboBox` state contract (issue #58; pinned `ComboBox_themeresources.xaml`), the arrow hover/press overlay painting the pinned `DropDownOverlay` surface — 30 px wide, 4 px margins, trailing-aligned, radius 4 — instead of the full-height arrow strip (2026-11-14 live defect; `editableComboArrowHoverSurfaceMatchesDropDownOverlay`, Standard/Compact × LTR/RTL); default Standard/Compact heights remain 32/24 px while large fonts grow the hint (`largeFontControlSizing`); open-popup keyboard-current paints the hover pill row-for-row via `popupRowIsKeyboardCurrent` (verified `comboOpenPopupKeyboardNavTracksHover`); live pointer/keyboard comparison remains; platform divergence 2026-10-28: on Wayland the popup open sweep and the entrance fade are skipped (`toplevelWindowEffectsUnsupported` — no toplevel `setOpacity`, popup-only grabs; first-open geometry evidence #27 still owed from a real compositor). Reopened and fixed 2026-11-16 (issue #72, combobox inside a settings card under Mica): cards carry no `SurfaceProperty`, so `paintsDirectlyOnBackdrop()` passed for the in-card combo and `CC_ComboBox` Source-cleared its rect, dropping the card's veiled fill at the rounded corners (fine with Mica off). The ComboBox and SpinBox now use `eraseForBackdropWithCardRefill(..., cardRefillToneFor(widget, true))`, the card-aware recipe already used by buttons; the parent-`SurfaceProperty` refill still runs when no backdrop is granted. `cardRefillToneFor` picks the nearest card's own fill role — a group card uses the Base veil, a SettingsCard uses the control fill (`QPalette::Button`, as `CE_ShapedFrame` paints it) — and the button/menu refill sites were moved onto the same helper: refilling a SettingsCard with Base left darker patches in the control's rounded corners (second-pass defect caught in the visual review). `comboBoxInsideCardKeepsCardFillOverComposited` seeds a card canvas with the correct per-family tone and asserts the rounded-corner pixels retain it under a granted Composited backdrop (RED for the bare erase: alpha 0; RED for a Base refill in a SettingsCard: wrong tone/alpha), paired with tone/geometry asserts, Dark/Light × Standard/Compact × group-card/SettingsCard × composited/NONE. Over a composited backdrop, a tab pane inside a SettingsCard owns the refill at a nested editor’s rounded corners. `comboBoxInsideCardKeepsCardFillOverComposited` checks the pane tint and the rendered corner in both themes and densities. |
| `QComboBox` popup native corner fringe (2026-11-11) | ComboBox / MenuFlyout acrylic surface, r8 at native HWND DPI (Qt r8 for the raster fallback) | Direct | partial — native DPI mismatch repaired 2026-11-12 for ComboBox, QMenu and tool-button flyouts; local Light/Dark × Standard/Compact repeatability and installed official Gallery 3.0.4.0 Light/Dark corner comparison completed with confirmed WinUI3 style. Prior Verified claim remains withdrawn; pinned-2.4, exact first-presented-frame and full motion/material/shadow parity are not claimed | Remaining mechanism reproduced on actual Gallery widgets with real native input: Qt DPR 4.21875 versus HWND DPI 192. DWM ignores `QT_SCALE_FACTOR`, so painting Qt r8 exposed untinted Acrylic between the larger painted curve and native corner. `popupCornerRadius` resolves `OverlayRadius * GetDpiForWindow / (96 * devicePixelRatioF)` only for an existing Windows popup with a granted native corner and no Qt mask; panel fill, stroke and menu-row refill share that radius. The full-rect Source clear still removes stale pixels; offscreen/masked paths retain Qt r8. `nativePopupPaintMatchesCornerDpi` was RED in all 12 cases (ComboBox/QMenu/tool-button × Light/Dark × Standard/Compact) and GREEN after correction. The supplementary 2026-11-12 comparison in `winui-2.4/observations.md` used the installed official Gallery 3.0.4.0 / bundled WindowsAppSDK 2.5.4-experimental at HWND DPI 192 versus Qt DPR 2. Official ComboBox, MenuFlyout, DropDownButton MenuFlyout and hosted SplitButton Flyout corners and the repaired Qt panels showed no untinted wedges in Light/Dark, with approximately 16 physical px (8 logical px) corner radii. Stroke contrast/antialiasing differ, and the ComboBox's straight side stroke is not visible in the Qt captures; pixel parity is not claimed. Official native bounds remained fixed while Qt's existing 12-logical-pixel whole-window opening sweep moved them; the SplitButton palette supplies corner evidence only, not MenuFlyout row-layout parity. Captures were not synchronized to the first compositor frame, and Qt captures excluded outer shadow margins. The 2.4 pin is unchanged and the row remains partial. |
| `QSpinBox` / `QDoubleSpinBox` | NumberBox inline placement + optional stacked Qt variant | Direct + consistency extension | partial — issue #57 resting elevation border reopened and repaired; official Windows comparison remains; issue #256 ground truth: pinned `NumberBox.xaml` sets `Background={ThemeResource TextControlBackground}` on the NumberBox and its TextBox template, the same brush as `DefaultTextBoxStyle` in `TextBox_themeresources_perf2026.xaml` (`ControlFillColorDefaultBrush`, dark `#0FFFFFFF` in `Common_themeresources_any.xaml`), so `QLineEdit` and `QSpinBox` must share one backdrop over a card | horizontal 36 px and vertical 32 px button partitions, compact 24 px editor height, RTL, click and underline extent tested; the vertical divider is inset 4 px at each end like the SplitButton divider (issue #246); Compact keeps the stacked button halves at 24x12 and the inline button pair at 27x24, preserving both Standard aspect ratios under the same 3/4 editor scale (issue #245; consistency extension, not an official template value); dark, keyboard and bounds live pass remains. `QAbstractSpinBox::PlusMinus` is a semantic variant within this covered control: the step buttons keep the pinned inline/stacked geometry but swap the NumberBox chevrons for Fluent **Add** (U+E710) and **Remove** (U+E738), pinned to the Microsoft Segoe Fluent Icons table (https://learn.microsoft.com/windows/apps/design/iconography/segoe-fluent-icons-font). This is a Qt `ButtonSymbols` extension, not an official NumberBox template state. |
| `QTimeEdit` / `QDateTimeEdit` without calendar popup | NumberBox frame with Qt time/date sections | Consistency extension | partial — inherits issue #57 unfocused elevation-border repair | CC_SpinBox owns the full frame; child editor paints no nested border; focused surface and section semantics remain unchanged. Calendar-popup date editors use ComboBox chrome instead. |
| `QCheckBox` | CheckBox | Direct | source-audited | off/on/indeterminate, hover/down, animated accept, reversal, focus. Reopened 2026-11-26: the dash and accept tick share one reveal, so a PartiallyChecked↔Checked switch kept progress at 1.0 and swapped glyphs with no animation. `triStateGlyphRevealRestarts` was RED (mid 1.0) then GREEN; the glyph now restarts from 0 on any non-unchecked glyph change. Live Gallery Space cycle confirmed partial dash and accept mid-frames before both settled states. |
| `QCheckBox[winuiToggleSwitch=true]` | ToggleSwitch | Semantic variant | source-audited | offscreen rest/hover/click/drag contract; tested travel midpoint/reversal, disabled and focus; pressed knob is a fixed radius-7 rounded rect (a 17×14 stadium), not an inscribed ellipse — issue #64, `togglePressedThumbPillShape` Standard/Compact, live press confirmed 2026-11-15; dark keyboard pass remains |
| `QRadioButton` | RadioButton | Direct | source-audited | off/on, hover/down dot sizes, group change, disabled, focus; checked-state switch is discrete (duration 0, `radioRapidClickResponsiveness`) — only dot hover/press sizes animate 250 ms Normal; rapid toggles track state like checkbox uncheck |
| `QSlider` | Slider; value popup uses ToolTip | Direct | partial — tooltip border reopened 2026-11-14 | Slider value popups map to the pinned `DefaultToolTipStyle` surface, not the stronger editor stroke. Route the popup panel through `PE_PanelTipLabel` so ordinary button tooltips and slider value tooltips share `tooltipFill` and `tooltipStroke`; preserve transparent outer corners on alpha-backed tool windows. `gallerySliderTooltipSurface` checks the real Gallery in Light/Dark × Standard/Compact on a native Qt platform. Windows compositor comparison remains.  official 4 px track, 18/22 px outer thumb, 10.32/14/8.52 px inner motion, value tooltip, LTR/RTL/inverted/vertical endpoints, drag, disabled, extreme-range ticks and mouse/keyboard focus covered by offscreen contracts; handle travel is `grooveLength - handleSize`, preserving Qt pointer-value mapping and keeping the 18 px hit rectangle inside the groove at both endpoints in Standard/Compact (the pinned Slider template places the thumb in an Auto-sized grid column within the full-width track); vertical `sizeHint()` RED 120×84 instead of 32×120 in both densities, corrected along the orientation axis, with the changed Light/Dark Gallery layout accepted by the user; inside opaque group cards the backdrop erase is skipped so the card fill survives on mica (`backdropSliderInsideOpaqueCardKeepsCardFill`, `backdropSliderRepaintDoesNotAccumulate`); local native Qt Light/Dark × Standard/Compact click/drag/clamp/release and Home/End checks passed 2026-11-13 at DPR 1 with matching rebuilt DLLs; pinned official native comparison remains The value popup paints with the owning slider’s style and palette. The native Gallery test covers a locally styled slider in a Fusion application. |
| `QProgressBar` | ProgressBar / ProgressRing substitute | Direct | source-audited | determinate/indeterminate, both axes, inversion, disabled, periodic repaint, deterministic freeze and timer cleanup are covered; vertical `sizeHint()` RED 120×83 instead of 21×120 in both densities, corrected along the orientation axis, with the changed Light/Dark Gallery layout accepted by the user; live comparison remains |
| `QTabBar` / `QTabWidget` | TabView; South/East/West dock tabs extend the same attached surface along the pane-facing edge | Direct + consistency extension | partial — issue #88 selected dock-tab surface reopened 2026-11-21 | Mapping: preserve the pinned North tab geometry, tokens and metrics; reflect/rotate its selected attached surface for South/East/West, with orientation-correct base strokes and separators. Stock QMainWindow tabification retains selection, keyboard, docking and document-mode semantics. Native Gallery bottom tabs reproduced a transparent selected tab before the fix; [Light/Dark before-and-after proof](images/dock-tabs.png) uses an identical temporary tabified-dock fixture. New orientations clear the full dirty-clipped tab rectangle before veiling, avoiding square attached-corner accumulation; the existing North backdrop-corner behavior is unchanged. Selected-shape/base contracts and real tabified-dock tests cover both themes, densities, directions and orientations; full official parity remains pending. Existing horizontal contract: official 100×32 min item and 12 px default type, 16 px icon, 32×24 close button, separators and selected attached surface; explicit large font raises the hint and paints with matching metrics (`largeFontControlSizing`); no legacy accent underline; over a live backdrop the pane card keeps `veiledCard(t.layer)` with an alpha-0 gap (`tabPaneCardVeilsOverComposited`, reopened 2026-10-03). Issue #23's East/West dock tabs now rotate labels and size the real tab rectangles vertically; the Gallery capture shows the labels, while `dockTabLabelOrientation` checks East/West ink direction and horizontal label centering in Standard/Compact. Pixel-exact Windows baselines were refreshed for the intentional horizontal centering change. Live WinUI comparison and merge remain pending. |
| popup `QListView` | ComboBox item | Direct | source-audited | selected pill, hover/down, row height, scrolling; open-popup arrows move the view current index (selection follows) and repaint the hover pill on the new current row while the value row keeps only its accent marker (`comboOpenPopupKeyboardNavMovesHoverPill`); Wayland: the popup window slides 0 px because the open sweep is skipped there — geometry itself is unchanged and identical to XCB |
| `QComboBox` popup interior under a granted popup backdrop (composited `Qt::Popup` container + view/viewport) | ComboBox flyout surface over Desktop Acrylic | Direct (backdrop extension of the ComboBox and popup `QListView` rows above) | fixed 2026-10-04 (round-2 capture: fully transparent horizontal band in every combo popup under Mica → RED `comboPopupViewportRebuildsPopupTint` viewport rect at alpha 0 → GREEN popup-tint refill; Gallery Mica re-capture puts y124..131 / y100..107 back at the tint 178/242, popup interior pixel-identical to NONE but the 1px flyout stroke and corner arcs, NONE popups byte-identical) | Mapping: with a granted popup backdrop the whole popup is ONE Qt-side tint layer — `popupSurfaceColor` at the popup tint alpha (178 Dark / 242 Light) laid by `PE_PanelMenu` over the DWM acrylic — plus item ink on top; `preparePopupSurface`'s composited branch owns that recipe (Window + Base on the same tint, no autofill, no opaque-paint claim, `DropdownContentMargin` `0,4,0,4`); the Show-time +8 height compensation runs once per container lifetime so reopened cached popups stay rows+8 with no viewport tail. Nothing inside the popup may leave a Source-cleared row behind: alpha 0 there has no material to reveal, it is a hole through the window. Recipe 1 (erase-then-fill with the popup tint) for the popup's own view/viewport `PE_Widget`; row pills keep recipe 3 (`clearForBackdropFill`); the row/pill geometry is unchanged. Mechanism evidence: `comboPopupViewportRebuildsPopupTint` (RED viewport rect Source-cleared to alpha 0 where the popup tint must stand → GREEN tint token preserved), paired with `paintsDirectlyOnBackdrop` and `contentsMargins(0, 4, 0, 4)` asserts, Compact-parametrized. Round-2 marks: Mica `dark/light-combo-popup.png` band y124..131 (Standard, 200×136) and y100..107 (Compact, 200×112) at alpha 0, NONE mode reads 178/242 there. Live re-review of an open combo popup under Mica remains before Verified. |
| `QLineEdit` + `QCompleter` (PopupCompletion) | AutoSuggestBox | Semantic variant | partial — live local interaction observed, full parity pending | stock editor + completer keep semantics, signals, focus, and hit testing; QStyle owns the popup surface and every row visual. Shared `paintPopupRowPill`/`popupRowPillRect` geometry remains 4,2 insets and 3px radius. CE/PE preserve resolved Base RGB with opaque row frames: `autoSuggestResolvedFramePreservesRgb` covers Light/Dark × Standard/Compact × rest/hover/leave. `autoSuggestPopupHitTestAndFallback` checks typed completion, both row gutters, row height and opaque fallback in the same four variants. Live local Gallery on 2026-09-29: Dark Standard typing `a`, Down×2, Enter selected Beta; Dark Compact left-gutter click selected Beta; Light Compact Escape retained `a`; Light Mica on/off/reopen popup stayed readable without ghosting. The opt-in PrintWindow popup suite passes Light/Dark (4/4 including init/cleanup) with legible opaque row captures. The native SendInput test skips honestly if Windows refuses process foreground; a GREEN automated keyboard run and full official side-by-side remain pending. |
| `QListView` / `QListWidget` | ListView | Direct | source-audited | official 40 px rows, padding, subtle hover/selected/down layers, accent selection pill, icons/checks, editing, disabled and keyboard focus; live pointer sequence remains |
| `QTreeView` / `QTreeWidget` | TreeView; multi-column header extension | Direct + consistency extension | partial — multi-column row highlight reopened (#86); Compact header proposal reopened 2026-11-19; custom column defaults regression reviewed 2026-11-20; #55 expander glyph size + icon-text gap fixed 2026-11-15 | official 28/24 px Standard/Compact rows, 4×2 margin, Fluent expanders, hierarchy, selected pill and keyboard focus. SelectRows paints a continuous highlight between adjacent columns using the TreeView row fill and outer insets. The Gallery regression exercises hover and selection across a scrolled column seam in both densities and directions. Windows-approved baselines for the two plain-tree fixtures and the two page-1 tree tabs were refreshed for the intentional seam fill (shared gallery set plus the Qt 6.8.3 overlay); all other approved pixels are unchanged. Multi-column tree headers extend the table header proposal: 32/24 px minimum height and 4/2 px per-side vertical padding, preserving fonts, horizontal padding, sorting, indentation and explicit column sizes. WinUI TreeView has no column-header template; this is a consistency extension, not an official Compact tree header. The existing Gallery plain-tree tab exposes Item/State columns for the density round-trip. Standalone headers and calendar grids keep their contracts. Native Gallery reproduction in both themes retained a 32 px header above 24 px Compact rows; the regression now passes at 24 px. `treeHeaderDensityGeometry` covers Standard/Compact × Light/Dark × LTR/RTL × 14/32 px header fonts, inherited switches, fixed heights and explicit column widths; `itemViewDensitySwitchFirstPaint` checks tree/table first frames in both directions, including a custom tree column default that previously kept the header at the old density. The dedicated Gallery-density suite checks selection, keyboard traversal, sorting, collapse/expand, resizing and round-trip on the real widgets; split out of the near-60 KB Gallery probe. Light/Dark [tree proposal illustration](images/tree-density-comparison.png); two focused Compact tree captures added and only the existing plain-tree fixture region refreshed in shared/Qt 6.8.3 baselines. Qt 6.12/6.8.3 density/Gallery-density suites and native interactions pass; tree header geometry and first-paint cases also pass at 125%, 150% and 200% logical scale on Qt 6.8.3. Each version produces 82 byte-identical captures across two runs. Full official side-by-side verification remains. Issue #55: the disclosure chevron painted at a full 12 px read larger/darker than WinUI, whose pinned `TreeViewItem.xaml` (@ 9f89c2da) renders the glyph at `GlyphSize=8` inside a 12×12 box (Padding=2), and the icon-to-label gap was QCommonStyle's ~6 px versus the WinUI Gallery template's 10 px spacer (`TreeViewTemplateSelectorSample` TextBlock Margin="0,0,10,0"). `PE_IndicatorBranch` now paints the chevron at extent 8 (LTR and RTL) and `SE_ItemViewItemText` anchors a decorated tree item's label to the decoration's trailing edge + 10 px. `treeBranchGlyphUsesWinUIGlyphSize` (RED ink width 8 vs 6 → GREEN) and `treeIconTextGapMatchesWinUI` (RED gap 6 vs 10 → GREEN), both Standard/Compact, in `tst_winui3alternateviews.cpp`. Approved Light/Dark page-1 tree baselines (tab-1/2/4/5, incl. RTL) refreshed for the intentional change; full offscreen suite 77/77. |
| `QTableView` / `QTableWidget` / headers | DataGrid-like extension | Consistency extension | partial — issue #85 wrapped-cell elision reopened 2026-11-20; issue #83 Compact geometry reopened 2026-11-19; custom column defaults regression reviewed 2026-11-20; previous Standard verification 2026-11-05 - live Gallery pass on the sorted Data grid header (pinned sort glyph, reserved 32 px trailing column, 12 px shared header/cell leading edge); #29 dark alternate-row contrast corrected 2026-10-28; #25 cell text inset added 2026-10-29; sort indicator pinned to the WinUI DataGrid template 2026-11-05; #63 header theme round-trip fixed 2026-11-15 | Issue #159 (2026-11-22): item-view text honours an explicit vertical alignment from `displayAlignment`; `AlignVCenter` is only the default when no vertical bit is supplied, so `Qt::AlignTop` cells render top-aligned like Fusion. `tableCellHonorsExplicitVerticalAlignment` was RED (top ink 51.7 == centred ink 51.7) before the fix. Issue #85 text policy: retain Qt's `wordWrap` and `textElideMode` semantics, but elide over-wide tokens and the last visible line within the existing 12 px cell gutters; with elision enabled, never expose a clipped next line. Taller content-sized rows retain multiline text, and explicit `ElideNone` remains unelided and clipped to the text slot. Calendar cells and non-table item views keep their existing rendering. Native Gallery reproduction and repaired Light/Dark × Standard/Compact pass on Qt 6.11.1 at 100%, Mica off; [before/after evidence](images/table-text-elision.png). `tableCellElidesOverflow` and `tableCellElidesLastVisibleLine` were RED on the original renderer; tests also retain fitting multiline text, painter-compatible fractional line spacing, tab/CR normalization, fitting hard-break prefixes, justified soft-wrap prefixes and visible discretionary hyphens, Hebrew/Arabic mixed text, LTR/RTL including right-aligned wrapped prefixes, horizontal/bottom alignment, all elide modes and 12 px gutters. Focused text tests pass at 125%, 150% and 200%. All 75 non-native/non-matrix CTests pass; two fresh runs produce 82 byte-identical snapshots, also byte-identical to untouched main. The approved-baseline gate still reports the same navigation-icon drift reproduced on untouched main; no unrelated baselines are refreshed. Standard retains its 36 px nominal row default (43 px with the local Gallery font) and 32 px header. Issue #83 Compact proposal: 28 px default/minimum rows and 24 px table headers with 2 px per-side vertical padding, keeping fonts, 12 px horizontal insets and the 32 px sort lane. Microsoft's [Compact guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/compact-sizing) has no DataGrid dimensions; pinned [Compact.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/dll/DensityStyles/Compact.xaml) reduces editor minima 32→24. This is a consistency extension, not an official template. Explicit non-default section sizes, larger delegate content, headers outside table/tree views and calendar grids retain their contracts; sections equal to Qt's automatic default follow the new profile, including one-shot content sizing that happened to equal that default (call resizeRowsToContents again or use ResizeToContents mode to retain content-driven layout). Fonts can enlarge Compact rows to fit inline editors. Native reproduction before the fix: Standard→Compact retained 43 px rows / 32 px header. Reuses the existing Data grid and global density selector; [light/dark proposal illustration](images/table-density-comparison.png). Full official side-by-side verification remains. Subtle row selection, sorting glyph, editing and scrolling tested; the sort indicator follows the pinned CommunityToolkit.WinUI DataGrid column-header template (`DataGrid.xaml` @ 080bdb9): `SortIconAscending` U+E74A / `SortIconDescending` U+E74B as a 12 px glyph centred in a trailing column of `MinWidth="32"` that the template lays out for every column (glyph opacity 0 while unsorted), so a sortable header never moves its label when a sort starts (`tableHeaderLabelKeepsLeadingEdgeWithSortColumn`; RED: the centred label jumped 15 px, GREEN: ink stays inside the reserved column) and `tableSortIndicatorGeometryContract` checks the 32 px trailing column, the 12 px arrow ink and the up/down head direction in LTR/RTL; header content is leading-aligned like the template's `ContentPresenter HorizontalAlignment="Left"` inside `Padding="12,0,0,0"` (Qt's AlignCenter default is kept only when the model publishes a `TextAlignmentRole`), so a reserved sort column never leaves a centred label visibly off-centre (`labelInk.left()` 56 → 12 in the same test); `tableHeaderContract` keeps the flat section, separator and label contract. Text and header share one leading edge: the pinned `DataGridTextColumn` gives its generated `TextBlock` a 12 px left and 12 px right margin (`DATAGRIDTEXTCOLUMN_leftMargin`/`_rightMargin`), the same 12 px as the header's `Padding="12,0,0,0"`, and `tableHeaderLabelKeepsLeadingEdgeWithSortColumn` asserts the cell text rect offset equals the header label ink offset (RED: 8 vs 12); explicit large header font paints with matching metrics (`largeFontControlSizing`); dark TableView reference is #2b Base / #2d alternate, versus pre-fix Gallery #27 / #3c; dark `AlternateBase` is now white@1 and `darkAlternateRowsStaySubtle` (Standard/Compact) checks rendered row geometry, palette token and <=3 RGB-level contrast. The Gallery's Data grid now opens with Control sorted ascending so the indicator is part of the deterministic matrix (approved `-page-1-tab-3` baselines refreshed 2026-11-05). No core WinUI DataGrid is claimed; live pointer/resize pass remains. Issue #63: after Dark→Light→Dark the horizontal header kept the Light palette while the body rebased, because the style's own previous rebase left the implicit-owner snapshot stale and the next toggle's `hasRuntimePaletteOverride` disowned the header as an application override. `refreshOwnedPalette` now re-syncs the implicit snapshot after each style rebase; `tableHeaderPaletteFollowsThemeRoundTrip` (Standard/Compact) asserts the header Base follows the view across the round trip (RED header stuck Light → GREEN). The header band must also contrast the alternate (even) rows in both themes: dark rests on `layer` (a touch brighter than the even row) and light now mixes 5% `WindowText` into `AlternateBase` (a touch darker), exposed as the `tableHeaderFill` token and painted by `CE_HeaderSection`; `tableHeaderBandContrastsAlternateRows` (Standard/Compact) asserts the token value and the rendered header/even-row ordering in each theme (RED light header #fd lighter than even #f6 → GREEN #f2 darker), and `headerRestVeilsOverComposited` veils the same token over a Mica backdrop. Full offscreen suite 77/77; light `-page-1-tab-3` baseline refreshed 2026-11-15 for the band tint (dark unchanged). Reopened 2026-11-19 for the codepointer CommitForm column-collapse defect: the real form uses `Commit` / `Status` / `File` with a checkable first column, `ResizeToContents` on 0/1, `Stretch` on 2, a left-eliding path delegate and non-user-resizable headers. The Gallery `Table view` page reproduces that header/delegate/column-mode composition as a todo list (`Task` / `Status` / `File`) at navigation row/page 6; `fixed.png` and `broken.png` are the Light Standard before/after evidence in the repo root and stay untracked. `CT_ItemViewItem` previously returned width 0 to `QStyledItemDelegate::sizeHint()`, so `ResizeToContents` fell back to the header label minimum and cell text was clipped; the style now resolves the intrinsic text/decoration/check extent through `QProxyStyle::sizeFromContents` and adds the pinned DataGridTextColumn's 12 px gutters on both sides for `QTableView`. Mechanism evidence: `tableResizeToContentsIncludesCellPadding` was RED (`column=43 textRect=18 text=64`) and is GREEN. Reopened again on the same live pass: `CT_HeaderSection` ignored `QStyleOptionHeader::text`/`fontMetrics` and returned padding only, so every `sectionSizeHint` collapsed to the 43 px font minimum and a checkable first column sized its header to the cell, eliding the title; it now measures the title (and icon when present), adds the 12 px leading/trailing padding, and reserves the pinned 32 px sort column when sorting is enabled. Mechanism evidence: `tableResizeToContentsKeepsHeaderLabelVisible` was RED (`hint=23 text=50`) and is GREEN. With the fix restored, the todo-list sections are `187,101,542` and the task label slot is 163 px; the reverted build collapses the `ResizeToContents` sections to the 43 px minimum and visibly clips task, status and path text (`broken.png`). Windows-approved baselines regenerated 2026-11-19: the new Table view navigation item shifts all 42 page captures, and four new page-6 captures were added. Approved in `tests/baselines/gallery` (Qt 6.12 raster) and the `gallery-qt/6.8.3` overlay; both snapshot matrices pass pixel-exact at 78 files. Issue #83 validation including the tree-header extension: 75 non-native/non-matrix CTests pass; density unit/API/widget suites also pass on Qt 6.8.3, plus native Light/Dark Gallery density round-trip, large-font editors, content sizing and first-paint checks. Qt 6.12 and 6.8.3 each produce 82 byte-identical captures across two runs; focused Compact tree/Data grid captures match across versions. Fresh-main table comparison changes only the two existing Compact Table view captures, with the Standard table unchanged; the tree-header extension also changes the two Standard plain-tree fixtures to expose Item/State columns. Approvals retain unrelated pixels and add two focused table baselines. The strict baseline gate is currently blocked by navigation-glyph drift reproduced on untouched main (and pre-existing Icons-page drift under Qt 6.12), not refreshed here. The Gallery density regression test checks that a custom default column width survives the switch while the header height follows density in Light and Dark. Rows hidden during a density switch retain their visibility state. A hidden row saved at the previous default follows the new default on reveal, while custom heights are preserved. Mechanism coverage: `tableHiddenRowsFollowDensity` exercises both directions, custom heights, and opting out with a custom default. |
| `QMenu` / `QMenuBar` | MenuFlyout / menu bar extension | Direct + extension | partial - in-card edge defect and popup reopen live-confirmed fixed 2026-11-05; full WinUI side-by-side verification and the Wayland motion rule remain | Existing menu contracts cover actions, layout, density, corners and same-HWND reopen. `menuMicaToggleKeepsPaintedEdges` repaired the Mica ON/OFF native acrylic band drift by recreating only hidden owned QMenu HWNDs. Short dark segments at the top/bottom border of the Dark Split popup came from combining Qt's raster mask with DWM rounding. The native path now uses DWM rounding alone when granted, keeping the raster fallback otherwise; native contracts check the grant, empty Qt mask and actual rounded corner capture. Live Gallery Mica ON/OFF and popup reopen no longer show the reported segments, and the user accepted the observed result. Opening motion remains the accepted 2026-09-09 deviation — on Wayland the divergence rule changed: the opening motion is skipped outright rather than approximated, because toplevel window opacity does not exist there (`toplevelWindowEffectsUnsupported`); full WinUI side-by-side verification remains. Reopened 2026-11-14: menu separators use the separate `DividerStrokeColorDefaultBrush` (Light black alpha 15 / Dark white alpha 21). |
| `QCalendarWidget` inline + popup | CalendarView + popup extension | Consistency extension | partial — reopened 2026-09-17 (inline defect); 2026-09-18 Mica regression RED captured (calendar-mica-red4-native.txt: granted-Mica inline body #ff212121 baked opaque vs unflattened composited ink #ca212121; offscreen 14 passed/8 skipped, fallback rows green) | Actual reported control: demo persistentCalendar in dialogPartsGroup, Mica off, not QDateEdit popup. Pinned [CalendarView template](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/CalendarView_themeresources.xaml) places header and days on ONE Background border: CalendarViewBackground → ControlFillColorInputActiveBrush. Same-commit Common_themeresources_any.xaml defines Dark #B31E1E1E / Light #FFFFFFFF, exactly existing Tokens::editorFocusedFill. For the plain opaque Gallery host, resolve that brush once over the existing group card (Tokens::layer over Tokens::surface); the resulting body/header pixels are opaque. This is NOT popupSurfaceColor, not alpha-forcing the raw brush, and not a new hardcoded colour. Idle navigation background AND border are SubtleFillColorTransparent; pointer-over/pressed use Subtle Secondary/Tertiary, focus retains FocusStroke. No geometry change. Old inline Standard-button policy is superseded; conflicting tests remain unchanged pending parent acceptance: density_widgets lines 1005, 1013–1015 (Base=layer, header=Window), 1112–1119 (Standard + Button=Window). Popup effective acrylic/fallback contract and previous popup evidence remain separate. Initial draft RED logs had an invalid header bounding-box-center probe and incomplete host hierarchy: not acceptance evidence. Corrected fixture RED native + offscreen with Windows fonts: 8 rows each (Light/Dark × Standard/Compact × body/buttons), 0 skipped. Actual body #808080/#111111 vs resolved InputActive #FFFFFF/#212121; valid empty-header pixels #F3F3F3/#202020; previous-button top-center stroke #E5E5E5/#303030. Group card independently matches layer-over-window oracle (#F9F9F9/#272727). Header membership, glyph clearance and geometry asserted; no equality-only transparent acceptance. Source audit: calendar CE_ItemViewItem Source-replaces rows with unresolved translucent Base (#80FFFFFF/#4C3A3A3A), while header uses opaque Window and Standard buttons retain stroke. Logs calendarheader-inline-{native,offscreen}-final-red.txt; earlier draft/valid-red logs are probe-development failures, NOT acceptance evidence. Live screenshot calendar-live-after-foreground.png has the same dark body #111111 versus empty header #202020. 2026-09-18 Mica fix RED→GREEN: inlineCalendarSurface restored to transparent seed under Composited (an intermediate edit had reverted it to unconditional opaque); backdrop toggle now re-runs owned palettes via refreshOwnedPalettes on effective-surface change (previously only theme switches did, so Mica toggles stuck opaque); Composited publish moved after island sync (publishing first refreshed against stale opaque islands via paintsDirectlyOnBackdrop); refresh re-syncs chrome/islands after recompute (generic rebase otherwise re-opaques them); inline nav-bar branch Composited-aware and empty stretch Source-fills (was double-blending veiled-over-veiled toward opaque). Mica RED logs calendar-mica-red4-native.txt (dark body #ff212121 vs veiled #ca212121) now GREEN: calendarheader 22/22 native + unit, density 21/21 native + unit (includes real-grant lane contract replacing the faked-effective poison rows, and grant-aware popup/auto-suggest asserts). Gallery PID 23260 DLL 4D20E78B (matches build), Mica ON with live DWM grant (attr38=2) confirmed; live inline-calendar Mica pixels pending (Dialogs-page navigation unresponsive to automation: nav reports selected while content stays on Controls). Pre-existing native topLevels 6→5 failure unchanged, triaged separately, not weakened. Reopened 2026-11-14: the QDateEdit `QCalendarPopup` maps to the contained CalendarView (CalendarDatePicker outer FlyoutPresenter is BorderThickness=0); the pinned CalendarView `Border` supplies the one 1 px `CalendarViewBorderBrush` → `ControlStrokeColorDefaultBrush` boundary (Light black alpha 15, Dark white alpha 18). The popup currently has no equivalent stroke because its full-size calendar child covers the parent; `calendarPopupBorderStroke` guards the exact Light/Dark token, outer-edge geometry, reuse and cleanup across Standard/Compact. The presenter keeps its 8 px popup clip while CalendarView retains its 4 px radius. Calendar month/year captions map to `CalendarViewHeaderNavigationButtonForeground` (`TextFillColorPrimaryBrush` at rest/hover, Secondary when pressed, Disabled when disabled). Qt's private QCalToolButton rewrites ButtonText from HighlightedText at rest; the style must ignore that legacy override only for these two calendar captions. Light contrast reopened 2026-11-14; native Windows comparison remains. |
| `QScrollBar` | ScrollBar | Direct | Verified 2026-11-22 — issue #109 visible thumb geometry matched to the pinned 6 px stroke; native Windows comparison against the official Gallery confirmed visually by the maintainer | official 12 px extent, 8→12 px *element* reveal, 400/500 ms delays, 167 ms reversal-safe expand/contract, arrows, 30 px thumb, RTL, disabled-zero-opacity and real `QScrollArea` interaction covered by offscreen contracts. Issue #109: the old painter drew the whole 8→12 px element as ink anchored to the trailing edge; the pinned `ScrollBar_themeresources.xaml` (commit `9f89c2da5a5502c263d9268fee224697c47ecb6e` in `docs/winui-2.4/manifest.json`) strokes the thumb element at `ScrollBarThumbStrokeThickness=6` with the transparent `ScrollBarThumbBorderBrush`, so the visible fill is a 2 px hairline at rest growing to a centred 6 px bar when expanded, with the contracted element offset `ScrollBarThumbOffset=2` px toward the trailing edge; hover arrows use the pinned template's own Segoe Fluent Icons glyphs `U+EDDB` (up, `VerticalDecrementTemplate`) and `U+EDDC` (down, `VerticalIncrementTemplate`) at `ScrollBarButtonArrowIconFontSize=8`, in `ControlStrongFillColorDefaultBrush` — the same `strokeStrong` brush as the thumb — with `ScrollBarButtonArrowScalePressed=0.875` when pressed; the earlier 14 px outline chevron was a hollow 11 px V and the intermediate vector shapes drifted from the reference. The 8 px box is centred on the exact continuous axis (`QRect::center()` truncates a 12 px rect to x=5) so the glyph ink shares the thumb's centre, and rendering through the themed-icon pixmap path keeps ClearType colour fringes out of the live window. `scrollBarContract` asserts the solid centre column, compact ink span and thumb-aligned centre of the hover arrow in both Light and Dark, RED before each fix; `scrollBarContract` and `scrollBarHorizontalAndReentry` pin the collapsed hairline at x/y=7..8 and a clear trailing side, paired with the unchanged geometry/state assertions; 2026-10-06 disabled-groove min-clamp (exact-178 forced the faint Disabled Base to an opaque white band in dark Mica; `disabledBarGrooveKeepsRoleAlpha`); the maintainer reviewed the native light/dark Gallery side-by-side against the official WinUI Gallery on 2026-11-22 and confirmed the visual match, which supplies the previously outstanding acceptance evidence. Collapsed-hairline device-edge snap (2026-12-12): both device edges of the ≤2.5px thumb snap to whole device pixels so fractional progress/scale cannot fringe it; `scrollBarHairlineColumns` pins equal columns at fractional progress and 1.25x paint and runs in the DPI rerun matrix (100/125/150/200), and a live normal-mode screenshot confirmed crisp `134,134` with clean neighbors |
| `QGroupBox` | Fluent card grouping | Consistency extension | Verified 2026-11-05 - live Gallery pass over the scrolled Dialogs page under Mica | Issue #158 (2026-11-22): the title paint honours `QStyleOptionGroupBox::textAlignment`, filling in left/centre only when the option leaves an axis unset; a right-aligned stock `QGroupBox` now moves its ink like Fusion. `groupBoxTitleHonorsAlignment` was RED (right ink == left ink) before the fix. plain/checkable, hover/down check, disabled, focus; over a live backdrop the card keeps its `veiledCard(t.layer)` fill and child viewport/editor/splitter paints never Source-clear it (`groupCardChildKeepsCardFillOverComposited`, reopened 2026-10-03) |
| `QSplitter` | Fluent separator | Consistency extension | partial — issue #272 brush collision fixed offscreen 2026-12-10; live Gallery side-by-side pending | both axes, hover, drag, clamp, release; issue #272: the grip no longer reuses the ScrollBar thumb's `ControlStrongFillColorDefaultBrush` — rest is pinned `ControlStrokeColorSecondaryBrush` (Light black alpha 41 / Dark white alpha 24), pointer-over reaches accent (the shared splitter/dock/toolbar grip language; three-dot sizer, dots growing slightly on hover/press so the grip reads nothing like the adjacent ScrollBar thumb pill, keyboard focus ring on the handle). Hover is handle-local: entering a pane must not light the grip (`splitterGripHoverOnlyOnHandle` was RED with the pane-hover grip painting accent, because CE_Splitter paints from the splitter-wide hover frame that ancestor Enter raises; the grip now scopes hover to the pointer over the handle rect in the painter's widget). The toolbar grip likewise repaints when the pointer crosses from a toolbar button onto the handle strip (`toolBarGripHoverFromButton` was RED scheduling no repaint). `splitterUsesDividerBrush` was RED with both strokes sampled at #868686 and is GREEN in Light/Dark, paired with token and 6 px/12 px geometry asserts; no official WinUI Splitter template exists (microsoft-ui-xaml#5346 open), so this remains a consistency extension. The deterministic matrix is byte-repeatable; the only captured pixel change is the dark splitter rest stroke (#363636 → #393939, 221 pixels in `dark-page-3-scrolled.png`), and that approved baseline was refreshed for exactly those pixels |
| `QDockWidget` | Fluent layer/card docking | Compound behavior + consistency extension | Partial — title regression reopened 2026-11-21, issue #87; Mica-toggle evidence reopened 2026-11-20 | Qt 6.11.1 Gallery reproduction: docked title remains 35 px in both densities, raised float/close buttons lack proper Subtle hover, and floating docks use a tiny native caption. Owned stock QWidget title-bar composition (only when the application has no custom title widget) disables Qt's native dock decoration; stock QToolButtons retain accessibility/click behavior and QStyle owns CE_DockWidgetTitle and Subtle states. The 32/24 px Standard/Compact perpendicular title minimum extends the editor minima in pinned [Compact.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/dll/DensityStyles/Compact.xaml), not an official WinUI docking template; retain #43's 8 px insets; the command is 20 px around #277's unchanged 10 px glyph in both densities (the default dock button's own extent), so the Subtle hover extends past the glyph instead of hugging it as the 16 px slot did; the command's trailing inset is pulled in by that glyph padding (`DockTitleButtonInset` 3 px) so the close mark's outer ink edge shares the caption's 8 px content inset. `dockTitleButtonsStayFlatAndInset` pins the 20 px SE slot, `sizeHint()` and same-DPR ink; it is RED with the slot at 16 px (Actual 16×16, Expected 20×20, both densities) and GREEN at 20, and the 70-case dock suite passes at 100/125/150/200%. The two scrolled-Dialogs baselines were regenerated from two byte-identical capture runs, and their entire diff is the two dock title strips (x302..1105, y409..508). Qt retains ignored-title mouse drag/double-click and floating resize. Preserve application custom/replacement title bars and detach only owned helpers on unpolish. Mechanism RED: `dockTitleComposition` measures 35 px across Light/Dark × Standard/Compact × horizontal/vertical × LTR/RTL; `dockTitleOwnershipLifecycle` finds no owned title. Repaired contracts cover shared SE geometry, Subtle rest/hover/pressed/disabled tokens, features, float/redock/close/resize and ignored-title double-click. A perpendicular layout strut prevents hidden-command content overlap; `dockTitleLargeFont` checks expanded DemiBold font metrics and runtime relayout; `dockTitleModifiedPlaceholder` compares modified and escaped caption markers against Qt's initStyleOption. `dockTitleStyleSwitch` covers QApplication's actual allWidgets snapshot and deferred deletion; `dockTitleButtonBackdrop` checks exact veiled command surfaces without alpha holes or accumulation (isolated renderer fixture, not a native grant). The default-off View → Dock widgets demo (Ctrl+Shift+D) preserves ordinary capture layout; `dockWidgetsDemoRemainsAvailable` checks Project, Files, Commit message and Output over two toggle cycles. The dock resize handle now derives hover only from its own option state, so a pointer anywhere in the application no longer lights it up (`dockResizeHandleIgnoresHostHover`); Native Qt 6.11.1 current-head Gallery pass at DPR 1 covers Light/Dark, Standard/Compact, Mica in both themes, pointer-over, held press/release, float/redock, floating-edge resize, drag midpoint/release and close with a hash-matched deployed style DLL; [unscaled before/after proof](images/dock-titlebars.png). All 77 non-native/non-matrix CTests pass; the 69-case dedicated dock-title suite passes at 100%, 125%, 150% and 200%, and on Qt 6.12. The glyph-size regression compares same-DPR canonical 12 px icon ink rather than a scale-sensitive float/close ink ratio. The Qt 6.12 matrix produces two byte-identical 82-image runs; untouched current main matches all approved frames, and the repair changes only the Light/Dark scrolled Dialogs dock fixture within x879..1118, y494..591. Those two audited frames are refreshed in shared and Qt 6.8.3 overlays (the original overlay frames were pixel-identical). Full official parity remains pending; previous 2026-11-02 title evidence is historical. |
| `QStatusBar` / `QSizeGrip` | Window footer / resize affordance — **bare material, recipe 2 (chrome reveal)**; grip paints no glyph (issue #110, 2026-11-22) | Consistency extension | fixed for the grip glyph (Windows live check pending); live resize/high-DPI still open | Mapping corrected by the round-2 mark: the footer is not a layer surface. Over a live material `PE_PanelStatusBar` erases and returns with no Window fill — only the 1 px top stroke — so the material shows through (recipe 2, chrome reveal); the opaque Window fill below that branch is the non-Composited fallback only. Issue #110 (screenshot of a dark footer with grip dots): WinUI 3 windows draw no resize grip — the native resize affordance is the window edge itself — so `CE_SizeGrip` now returns true without painting any ink; the grip widget stays for layout and the 16 px `PM_SizeGripSize` metric and resize behavior are unchanged. Top separator, automatic grip discovery kept as covered; live resize, high-DPI comparison and the Windows-side visual re-check remain |
| opted-in `QDialog` / `QMessageBox` | ContentDialog | Compound mapping | partial — footer separator reopened 2026-11-14 | `messageBoxContentDialogContract`, `messageBoxRichTextLabelsDoNotOverlap`; distinct content and command/footer surfaces, 320×184 minimum, 24 px content margin, 12 px spacing, accent default button, Fluent message glyphs and 83/250 ms show motion; standard icons: `SP_DialogSaveButton` → Save (E74E), `SP_DialogYesButton` → Accept (E8FB), `SP_DialogOkButton` → ReturnKey (E751); live modality/dismissal/dark comparison remains Footer separators map to `CardStrokeColorDefaultBrush` (Light black alpha 15 / Dark black alpha 25). Live Dark comparison 2026-12-11 against installed Gallery 3.0.4.0 ContentDialog showed the same surface/footer/accent-default structure; not pixel-exact, so the row stays partial |
| `QWizard` / `QWizardPage` | Multi-step dialog composition | Consistency extension | partial — application palette override regression reopened 2026-11-21, footer separator reopened 2026-11-14 | separate content/footer surfaces and automatic accent Next/Finish roles are covered; the command strip now sits on the same `SolidBackgroundFillColorBase` token as ContentDialog's CommandSpace (`dialogCommandFillColor`, `#202020` Dark / `#F3F3F3` Light) instead of the app chrome `Window` tone that made it indistinguishable from the raised body, and it is reparented into Qt's full-size wizard body host - as a sibling it was painted under that host and never showed, which is why the strip read as body `#2C2C2C`; `wizardSurfaceContract` and `wizardOpenThemeSwitchLifecycle` assert the footer fill against the token in both themes. Qt <= 6.11 also flipped every wizard to `AeroStyle` on its first Show even when `SH_WizardStyle` answered `ModernStyle` (Qt initializes `vistaInitPending` to true; 6.12 only sets it for AeroStyle), which offset the body host by the Vista title bar and pushed the command row out of the client rect; polish now re-asserts `ModernStyle`, and `wizardSurfaceContract` pairs the footer pixel with `wizardStyle()` and the host's top edge. Native navigation, cancellation, RTL and live WinUI comparison remain Reopened 2026-11-14: ContentDialog-style footer separators map to `CardStrokeColorDefaultBrush` (Light black alpha 15 / Dark black alpha 25), not the white Dark control stroke. Reopened and fixed 2026-11-16 (issue #73, dark-mode header "weird lighter rectangles"): Qt's ModernStyle header (`QWizardHeader`, its title label and the two placeholders) autofills `QPalette::Base`; the translucent WinUI Base (`#3A3A3A@76` Dark / white@128 Light) stacked over the content surface drew lighter rectangles behind the title/subtitle. The wizard chrome uses the same opaque tone for Base and Window, so the header resolves uniformly to `#2C2C2C` / `#FCFCFC`. Wizard pages and their controls use the standard Base role. `wizardHeaderUsesUniformSurface` pairs the chrome palette assertion with header-band/body pixel equality. `wizardOpenThemeSwitchLifecycle` checks that an embedded text editor keeps the standard Base role through Dark, Light and Dark. The dark/light wizard gallery baselines were regenerated from a faithful offscreen capture (verified byte-identical to the old baseline with the fix reverted) and the diff reviewed. The queued surface refresh retains application palette overrides. `wizardPreservesApplicationPalette` covers explicit overrides and wrapping proxy styles through page navigation and a theme switch. |
| `QAbstractItemView[winuiNavigationView=true]` | NavigationView item | Semantic variant | partial - in-card defect live-confirmed fixed 2026-11-05, uniform-mica direction accepted; 2026-10-06 uniform-mica reversal (reviewer: no added pane backgrounds — shell pane and palette preview stay on the bare material) | style-owned delegate, real click, selected-pill transition, palette ownership and Mica/theme restoration tested; `Selected` / `PointerOverSelected` / `PressedSelected` map to Secondary / Tertiary / Secondary. `navigationSelectedStateFill` reproduced the reversed order RED across Light/Dark × Standard/Compact, then passed GREEN after correcting those fills. `navigationIconlessTextInset` likewise reproduced the 42px iconless inset RED, then passed GREEN at 18px, retaining 42px when an icon exists; the pinned XAML has `IconCollapsed` column width 8px and content margin 4px. Compact official instance, mouse-down frame, keyboard focus and motion remain unverified |
| `QFrame[winuiSettingsCard=true]` + child `[winuiSettingsCardExpansion=true]` / settings-card and SettingsExpander composition | Gallery Settings page | Semantic variant + compound behavior | partial — issue #111 corner-radius defect reopened and fixed 2026-11-22; issue #56 reopens icon alignment, expansion separator/margins and chevron ink (2026-11-14); Windows offscreen gallery baselines refreshed at the merged head 2026-11-14 (four Settings pages, scope-audited, see `validation/issue56/`), current-head Windows CI pending; animation lifecycle reopened and fixed 2026-11-13; local native Qt Light/Dark × Standard/Compact expansion, reversal, keyboard, rapid toggles, hide/show, resize and close-during-collapse pass completed with matching rebuilt DLLs at DPR 1; pinned official comparison remains before restoring the prior 2026-11-07 Verified status; `settingsCardExpansion`, `settingsCardStockExpansionAnimationLifecycle` and `settingsCardCornerRadius` cover motion, application/per-widget style replacement and the pinned corner radius | Issue #111 (2026-11-22, live report): the card frame was painted with the overlay/flyout radius 8 instead of the control radius 4, which read as an over-rounded card beside the official Settings page. The pinned template settles it: `SettingsCard.xaml` (CommunityToolkit/Windows `a2fa47ad`) sets `CornerRadius="{ThemeResource ControlCornerRadius}"` on `DefaultSettingsCardStyle`, and `CornerRadius_themeresources.xaml` (microsoft-ui-xaml `9f89c2da`) defines `ControlCornerRadius` 4,4,4,4 and `OverlayCornerRadius` 8,8,8,8. `CE_ShapedFrame`'s settings-card branch now erases and paints the surface at `ControlRadius`, so the shared `controlSurface()` call site carries the pinned value. `settingsCardCornerRadius` asserts the rendered frame is pixel-identical to the pinned control surface and measures the fill arc (first interior-fill column = ControlRadius in the first row below the top stroke) in Light/Dark × Standard/Compact × LTR/RTL — RED at 8 px before the fix, GREEN after. The four Settings captures (light/dark × Standard/Compact page 2, shared baseline and the Qt 6.8.3 overlay, which stay raster-identical for these pages) were regenerated and scope-audited to the card stack (bbox x 288..1152, y 130..358); the unrelated pre-existing Qt 6.12 Icons-page drift was reproduced with the fix reverted and left untouched. The keyboard-focus ring keeps its existing insets/radii and stays inside the corrected corner; no pinned source backs changing them yet. Mapping: the card is `SettingsCard.xaml` (CardBackgroundFillColorDefault, 1 px CardStrokeColorDefault, ControlCornerRadius, Padding 16,16,16,16, MinWidth 148, MinHeight 68, header icon MaxSize 20 with Margin 2,0,20,0, header text panel trailing margin 24, description `SettingsCardDescriptionFontSize` 12). `winuiSettingsCardExpansion=true` on the direct child marks the collapsible content; `winuiSettingsCardExpanded` is the read/write state. The style owns the header hit area (up to the child's y), StrongFocus with a keyboard-only ring, the ChevronDown glyph in a 32×32 box with Margin 0,0,8,0 (16 px glyph rotating 0→180°), and the expand 0.333 s / collapse 0.167 s splines from `SettingsExpander.xaml` (`components/SettingsControls`, CommunityToolkit/Windows `main`). The compiled `SettingsCard` shares these duration/easing definitions and paints the same 16 px glyph through the style. Stock card size policy is Fixed vertically like the compiled widget, so a stretched page gives spare height to its trailing stretch. Density does not alter the pinned card metrics (Compact covered by a data row). Issue #56 mapping declared before implementation: preserve stock Qt composition; QStyle paints the header/content seam with `ExpanderContentBorderBrush` = `CardStrokeColorDefault` (black alpha 15 Light / 25 Dark, not ControlStroke or FlyoutStroke). `ExpanderChevronForeground` = TextFillColorPrimaryBrush. Header icon layout reserves its actual 2 leading + 20 icon + 20 trailing pixels, without centering inside the full 42 px lane. Compose SettingsExpanderItemPadding 58,8,44,8 with ExpanderContentDownBorderThickness 1,0,1,1, the item top border 0,1,0,0 and ContentPresenter Margin 0,-2,0,0: effective content margins 59,7,45,9 (mirror horizontally in RTL). Header padding includes the same 1 px border (icon x19, text x59). Map one DefaultSettingsExpanderItemStyle item: MinHeight 52 with presenter -2 and content border +1 gives a 51 px minimum band, with a 35 px vertically centered content row. Multiple arbitrary child rows and ItemsHeader/ItemsFooter are not claimed as item-template mappings. The compiled helper retains its pre-existing 12 px vertical header padding; it does not claim full SettingsExpander header parity. SettingsControls source pinned to CommunityToolkit/Windows `a2fa47ad72cb95ed81f3ff0885da627a5fd6c14e`, `components/SettingsControls/src/{SettingsCard/SettingsCard.xaml,SettingsExpander/SettingsExpander.xaml}`; Microsoft Expander/Common resources remain pinned to `9f89c2da5a5502c263d9268fee224697c47ecb6e`. No new widget, QSS or per-widget paint. Compiled SettingsCards measure wrapped expansion content at the available width after applying the pinned margins. `settingsCardWrappedContentFits` checks resizing while expanded, and `settingsCardReplacesDestroyedContent` checks that a replacement attaches to the same host after external deletion. |
| `Top-level QWidget[winuiBackdrop=mica]` (+ `micaalt`, `acrylic`) | Window SystemBackdrop (Mica / Mica Alt / Desktop Acrylic via `DWMWA_SYSTEMBACKDROP_TYPE`) | Direct | partial — client background erase reopened 2026-11-20; caption lifecycle reopened 2026-09-19 | Mapping: the granted top-level non-popup client dispatches a rectangular recipe-2 erase, preserving its dirty clip and leaving window rounding to the native compositor. Disable restores the original background attributes; no dock metrics or visuals change. `micaToggleClearsVacatedClientPixels` was RED in eight native Light/Dark × Standard/Compact × original-styled-background cases: the actual backing store retained a hidden child's accent pixels. Clearing the non-popup `WA_NoSystemBackground` dispatch veto and arming `WA_StyledBackground` makes those cases GREEN across two enable/disable cycles, including original-attribute restoration. `windowBackgroundEraseIsRectangularAndClipped` was RED at the uncleared corner in four Light/Dark × Standard/Compact cases, then GREEN with a rectangular top-level erase and unchanged pixels outside the dirty clip; popup windows retain their rounded erase and the null-widget call remains a no-op. The native dock regression samples the backing store during each widget paint event. The native Gallery theme-switch/disable check uses a widget capture for its theme assertions. Reliable live first-presented-frame and official side-by-side verification remain incomplete; these mechanism tests do not restore Verified status. `applyBackdrop` maps to DWM `DWMSBT_MAINWINDOW`/`TABBEDWINDOW`/`TRANSIENTWINDOW` + full-frame extend, opaque `Painted` fallback offscreen/refused; single erase policy in `winui3helpers_p.h` (shared gate + recipe 1 erase-then-fill default, recipe 2 erase-means-transparent, recipe 3 `clearForBackdropFill` for acrylic popup pills) + island scroll guard + chrome/content transparentize/restore covered by `backdropLifecycleContract`, `backdrop*DoesNotAccumulate`, `islandScrollPostsFullViewportRepaint`, `materialErase*`, theme/chrome/resize/expose/move contracts; caption evidence below; broader live compositor verification remains. |
| `QTabWidget` pane + item-view card inside `winuiSurface=content` under a live backdrop | TabView content card over SystemBackdrop (same veiled LayerFill card recipe as the Fluent group card) | Direct (backdrop extension of the TabView/ListView rows above) | Verified 2026-11-05 - live Gallery pass over the Collections page under Mica (defect 2026-10-03) | Mapping: NONE mode keeps the opaque `t.control` pane card with a `t.surface` gap (unchanged, snapshot-matrix covered). Over a Composited material the pane keeps `veiledCard(t.layer)` — white@128 Light / (58,58,58)@76 Dark, the same token group cards use, clamped by `VeiledCardAlpha` — while the island gap around the card and the window chrome stay alpha 0. `QTabWidget` and its pages are keep-opaque container cards (recipe 1 fill via `PE_FrameTabWidget`, never transparentized by `syncContentSurfacesForBackdrop`), and a child `PE_Widget` Source-clear inside the card is skipped by the shared card guard. Mechanism evidence: `tabPaneCardVeilsOverComposited` (RED pane alpha 0 / transparent card canvas → GREEN veiled card tone + alpha-0 gap); recipe state re-scoped in `tabPaneCardLinksStayOpaqueWhileIslandSharesMaterial`. The pane's top stroke sits on the tab bar's last row (`PM_TabBarBaseOverlap == 1`), and the unselected tab shape used to Source-clear its whole rect — erasing that 1 px hairline to alpha 0 over the material while NONE kept it, so the Collections strip lost its separator; the clear now stops one row short, and `galleryTreeKeepsCardFillOverComposited` reproduces the real Designer tree (RED `row 31 … #00000000` → GREEN stroke composited over the pane veil, with the bare-strip alpha-0 and token/geometry asserts paired). Live re-review of the Collections page under Mica remains required before Verified. |
| child viewport / editor / splitter / check / lineedit inside an opaque card under a live backdrop | child control over a card surface (WinUI paints children on the card, never a hole to the material) | Consistency extension (backdrop contract of the `QGroupBox` row above) | Verified 2026-11-05 - live Gallery pass; defect 2026-10-04 fixed, mechanism green 2026-11-05 - the shared `insideOpaqueCard` guard keeps card children on the card fill, and the `palettePreview` card itself is bare material by the 2026-10-06 uniform-mica direction; the pass covered the in-card item view, editor, checkbox and line edit plus the Dialogs-page splitter panes and table viewport | Mapping: the card keeps its `veiledCard(t.layer)` fill, and a child that paints straight onto the material by the shared gate must never Source-clear the card fill — the slider/scrollbar precedent (`backdropSliderInsideOpaqueCardKeepsCardFill`, `scrollBarInsideOpaqueCardKeepsCardFill`) is now the shared `insideOpaqueCard` guard used by the `PE_Widget` erase path, the scroll-chain/bare-container sync, and the range-control erases. Viewport/editor/splitter children inside a card are not transparentized (no `WA_StyledBackground`, no zero-alpha Window role), and even a directly dispatched `PE_Widget` erase returns without clearing. Selected/hovered item rows rebuild the card tone under the pill (same erase-then-fill, `treeSelectionKeepsCardFillOverComposited`, 2026-10-06). Mechanism evidence: `groupCardChildKeepsCardFillOverComposited` (RED card canvas punched to alpha 0 under the viewport/editor → GREEN card tone survives, paired token/geometry asserts). Live re-review of the scrolled Dialogs page under Mica remains required before Verified. |
| Standard-flavour button child inside an opaque `QGroupBox` card under a live backdrop (gallery `floatDockButton` in `dockGroup`) | Fluent Button over the group card: ControlFillColorDefault composites ON the card's LayerFill, never on the bare material | Consistency extension (backdrop contract of the `QGroupBox` / card-child rows above) | fixed 2026-10-04 (round-2 capture: 32 px unfilled band → RED `standardButtonInsideCardKeepsCardFillOverComposited` seeded card canvas punched to alpha 0 → GREEN card-tone rebuild, with a backdrop-off pairing that fails when the rebuild is not tied to the erase; Gallery Mica re-capture band reads (91,91,91,87) Dark and white@217 Light — card tone ⊕ control fill — while card band y405..448 and island gap y388..403 stay 0-changed and NONE stays byte-identical) | Mapping: the button keeps its translucent control fill (dark `QPalette::Button` = white@15, `Mid`/`Midlight` strokes white@18/24) and lays it OVER `veiledCard(t.layer)` — in NONE the opaque card makes that composite read #343434, under Mica the same two layers read card@76 + white@15. Recipe 1 in two layers: the button's `eraseForBackdrop` Source-clears its rect and must rebuild the card tone first (`insideOpaqueCard`, the same guard the `PE_Widget` erase and the range-control erases already use), then `controlSurface` lays the control fill; the Subtle/Navigation rest branch already rebuilt the card tone this way and stays untouched. Mechanism evidence: `standardButtonInsideCardKeepsCardFillOverComposited` (RED seeded card canvas punched to alpha 0 by the panel erase → GREEN card tone survives under the translucent control fill), paired with `paintsDirectlyOnBackdrop` / card-tone `QCOMPARE` asserts, Compact-parametrized. Round-2 marks: `captures-mica/dark-page-3-scrolled.png` band y449..480 x309..1118 read white@15 only in Dark Mica — Light Mica read the fill alone at white@179, the same missing card tone just far less visible — while NONE keeps the opaque card composite #343434, while y405..448 (card band) and y388..403 (island gap) must NOT change. Live re-review of the scrolled Dialogs page under Mica remains before Verified. |
| `QWidget#palettePreview` palette-lab preview card under a live backdrop (gallery `palettePreview` + `previewCheck` / `previewEdit` children) | Fluent card surface over SystemBackdrop (same veiled LayerFill card recipe as the `QGroupBox` card) | Consistency extension (backdrop contract of the `QGroupBox` / card-child rows above) | Verified 2026-11-05 - live Mica pass; defect 2026-10-04 resolved by direction 2026-10-06 - the preview card's NONE background is implicit and uniform with the page, so under Mica it stays on the bare material and no veil is claimed; `palettePreviewCardKeepsCardFillOverComposited` asserts the bare panel, its self-painted children and the NONE twin; the maintainer's live pass confirmed the preview strip showing the material with its button, checkbox and editor solid `2026-11-05` | Mapping: NONE keeps the opaque card composite (unchanged). Over a Composited material the `palettePreview` widget is a recipe-1 card (`PE_Widget` lays `cardVeil(t.layer)` — exactly `VeiledCardAlpha`, since the standard Base layer is itself translucent and min-clamping would wash the card to raw wallpaper; opaque windows keep the full card tone). The sync arms the plain card with `WA_StyledBackground` (remembered autofill off while armed, restored on toggle-off) so the veil has a dispatched painter in real paint — without the arm Qt autofills the rebased opaque palette and the card reads solid black in dark mode. It is a `keepOpaqueContainer` (via `isCardSurface`, already naming this object) so `syncContentSurfacesForBackdrop` never transparentizes it or arms its children, and the `insideOpaqueCard` child walk finds it (a structural ancestor match — `paintsDirectlyOnBackdrop`'s opaque-island walk cannot see the card, and never reaches this subtree). The `CE_PushButton` / `CE_CheckBox` (`previewCheck`) / `PE_PanelLineEdit` (`previewEdit`) children erase-then-refill the card tone (button Fix-B mirror): the panel erase Source-clears the child rect, then the card tone is rebuilt first and the control ink laid over it. Mechanism evidence: `palettePreviewCardKeepsCardFillOverComposited` (RED seeded card canvas punched to alpha 0 by the container/checkbox/lineedit erases → GREEN card tone survives under/with the control ink, paired with `paintsDirectlyOnBackdrop` / card-tone `QCOMPARE` asserts, dark/light x density). Live re-review of the Palette lab page under Mica remains before Verified. |
| NavigationView sample inside an opaque `QGroupBox` card under a live backdrop (gallery `standardDensityNav` / `compactDensityNav` in `densityComparisonGroup`) | NavigationView item over the group card: rest rows keep the card LayerFill, never a hole to the material | Semantic variant (backdrop contract of the NavigationView / `QGroupBox` rows above) | Verified 2026-11-05 - live Mica pass; defect 2026-10-04 fixed, mechanism green 2026-11-05 - in-card rest rows refill `cardVeil(t.layer)`; `navSampleInCardKeepsCardFillOverComposited` plus the real-Gallery Mica alpha probes in `winui3style_galleryprobe`; the maintainer's live pass over the standard and compact density cards confirmed no material showing through the nav rows `2026-11-05` | Mapping: NONE keeps the opaque card composite (unchanged). Over a Composited material both the top-level NavigationView and the palette preview stay on the bare material (recipe 2, reviewer-directed uniform-mica 2026-10-06: their NONE backgrounds are implicit, so any added fill reads as dirt on the wallpaper); the in-card sample is recipe 1: `prepareNavigationSurface` / `refreshNavigationPalette` early-out via `insideOpaqueCard` (never transparentized), the item-delegate erase is skipped in the card, and rest rows composite over `cardVeil(t.layer)` (exact `VeiledCardAlpha`). Mechanism evidence: `navSampleInCardKeepsCardFillOverComposited` (RED view Base/Window punched to alpha 0, GREEN opaque card tone survives, dark/light x density) paired with updated shell-pane asserts (top-level nav rest rows stay cleared, recipe-2 alpha-0 contract restored per reviewer uniform-mica direction). Live re-review of the density panels under Mica remains before Verified. |
| `QMenuBar` sample inside an opaque `QGroupBox` card under a live backdrop (gallery `standardDensityMenu` / `compactDensityMenu` in `densityComparisonGroup`) | Menu bar extension over the group card: bar keeps the card LayerFill, never a hole to the material | Direct + extension (backdrop contract of the `QMenu` / `QGroupBox` rows above) | Verified 2026-11-05 - live Mica pass; defect 2026-10-04 fixed, mechanism green 2026-11-05 - the in-card bar refills `cardVeil(t.layer)` while the shell bar stays recipe 2; `menuSampleInCardKeepsCardFillOverComposited` plus the real-Gallery Mica alpha probes in `winui3style_galleryprobe`; the maintainer's live pass over both density cards confirmed the bar keeps the card tone and the shell bar still reveals the material `2026-11-05` | Mapping: NONE keeps the opaque card composite (unchanged). Over a Composited material the shell menu bar keeps recipe 2 (erase-means-transparent reveal, UNCHANGED); the in-card sample is recipe 1: `makeChromeSurfacesTransparent` skips bars with `insideOpaqueCard`, and `PE_PanelMenuBar` / `CE_MenuBarEmptyArea` / `CE_MenuBarItem` refill `cardVeil(t.layer)` (exact `VeiledCardAlpha`) when the erase ran in a card (mirror of button Fix B). Mechanism evidence: `menuSampleInCardKeepsCardFillOverComposited` (RED bar Window punched to alpha 0, GREEN veiled card tone, dark/light x density) paired with `shellMenuBarRevealsMaterial` (top-level bar still alpha 0) and the opaque `QLineEdit` password reference. Live re-review of the density panels under Mica remains before Verified. |
| `QRubberBand` | Selection marquee (no WinUI equivalent) | Consistency extension | Verified 2026-11-07 - live Gallery pass on the Collections page (dragged marquee over the List view); WinUI 3 has no rubber-band element, so no pinned template backs the value | Drag-selection marquee over item content. Mapping: the marquee borrows the style's own selection accent (`QPalette::Highlight`, the role the item-view selection marker paints) as a 1 px stroke, with the same accent at 20% (alpha 51) for the body so the rows it sweeps stay readable, and a solid body only when Qt asks for an `opaque` band on drag previews. Mechanism evidence: `rubberBandUsesSelectionAccent` renders `CE_RubberBand` into an image on one state and compares pixels with the token (RED: base-style corner `#fc181818` → GREEN selection-accent stroke, 20% body, alpha 255 when `opaque`). Reachable in the Gallery on the Collections page, List view tab (QListWidget with ExtendedSelection plus `selectionRectVisible`, since Qt 6 only draws the marquee in ListMode when that property is on): press on the empty area below the rows and drag. `galleryRubberBandReachable` drives that drag through the real `.ui` and asserts the painted accent outline spans the dragged rectangle (Qt 6 paints `CE_RubberBand` inside `QListView`, it creates no `QRubberBand` widget). |
| `QKeySequenceEdit` | KeyTip-style filled keycaps over the TextBox shell (WinUI 3 has no shortcut recorder and no keycap control) | Consistency extension | source-audited + Gallery example; no WinUI element backs a recorder, so the field is claimed through the `QLineEdit` TextBox contract (row 185), not a new template; Light/Dark Gallery grabs reviewed 2026-11-17; live recording-state comparison remains | Shortcut recorder field. Mapping: Qt renders the recorder as one stock `QLineEdit` covering the whole widget, so the style adds nothing - at rest the surface is the TextBox rest field (unfocused fill, 1 px card stroke, 10 px text inset) and while it records it shows the TextBox focus state. Mechanism evidence: `recorderInheritsTextBoxField` (offscreen) asserts the child covers `recorder.rect()`, its text is the sequence, the size hint height equals a `QLineEdit`'s, and four field pixels (right fill, left edge, top edge, bottom edge) match an unfocused `QLineEdit` of the same size. Gallery exposure: the Controls page Input group contains `shortcutEdit` (Ctrl+K) and `modifierShortcutEdit` (Win+Shift+K) so both text and glyph caps are visible. The chosen badge presentation is a consistency extension, not an official WinUI template: WinUI 3 exposes only `KeyboardAccelerator` (a non-visual Key/Modifiers object) and renders it as a plain right-aligned `KeyboardAcceleratorTextBlock` in menu flyouts (microsoft-ui-xaml `MenuFlyout_themeresources.xaml`; PR #7197 merge 65a7d54); its only key-like visual is the KeyTip badge with `KeyTipBackground` / `KeyTipForeground` / `KeyTipBorderBrush` / `KeyTipPadding` / `KeyTipBorderThemeThickness` resources (Microsoft Learn `windows/apps/develop/input/access-keys`, git 35e19e6). Windows 11 Settings and PowerToys Keyboard Manager keycaps are app-level compositions, not framework templates. Qt exposes no QStyle entry for the recorder's text, so the style itself detects the recorder's private editor (its parent is a `QKeySequenceEdit`), paints the keycaps inside the TextBox panel primitive and returns an empty `SE_LineEditContents` slot so Qt's line control cannot draw the raw sequence (or caret/selection) over them; every Fluent pixel stays in QStyle, token values stay in `winui3tokens_p.h`, and the Gallery keeps a stock `QKeySequenceEdit` with no composition helper. Modifier keys use spelled-out names (`Win`, `Shift`) instead of glyphs: the drawn Windows logo and Segoe modifier glyphs read as badges rather than keys at 20 px, and Segoe Fluent Icons has no official Windows-logo glyph (E8A9 is ViewAll). Contrast-resolved `textOnAccentPrimary` ink replaces fixed white for arbitrary accents. Under a comparison style the keycap path is not installed and the stock QLineEdit paints the sequence, so swapping the style never leaves an empty field. The separator characters are preserved while parsing: An antialiased drawn 6 px dot with an outline in the same `textOnAccentPrimary` ink as the cap labels (white in Light, dark in Dark) and the cap's accent fill is overlaid on the seam after both caps are painted, so keys of a chord nearly touch; a wider gap with a comma separates chords, so a two-chord sequence reads `Ctrl • C , Ctrl • G` instead of gluing tokens into one cap or using a literal `+`. The caps read the editor's text at paint time, so keys are visible while being recorded, before the one-second finish timer emits; `galleryshortcut_unit` asserts the editor text carries the unfinished `...` marker while no `keySequenceChanged` has fired, that the rest frame holds no native TextBox ink over the caps, and that a comparison style falls back to Qt's own line edit. Chord coverage includes literal plus and comma keycaps. When the complete sequence does not fit, an ellipsis follows the last whole keycap and the ordinary tooltip exposes the full shortcut. Live comparison against the WinUI Gallery remains pending. |
| `QToolBox` | Expander (accordion of single-open expanders) | Direct | Verified 2026-11-07 - live Gallery pass on the Dialogs & states page in light and dark (header cards, chevron hover/press, 0→180° rotation on page change); pinned to Expander_themeresources.xaml + Expander.xaml (microsoft-ui-xaml `9f89c2da`, schema 2.4) | Page headers paint as Expander headers: card fill (`ExpanderHeaderBackground` = CardBackgroundFillColorDefault) with a 1 px CardStrokeColorDefault border that is identical in every state, `ExpanderHeaderPadding` 16 px text inset, `ExpanderChevronMargin` 20,0,8,0 around a 32 px chevron button with the 12 px E70D (collapsed) / E70E (expanded) glyph, ControlCornerRadius 4, and the ExpandDown state's top-only header corners. Only the chevron surface reacts to the pointer (SubtleFillColorSecondary/Tertiary); the base style's bold selected header is replaced by Body typography. Qt owns two values and they stay shortfalls, not claims: `QToolBoxButton::sizeHint` is fontMetrics + 8 (measured 27 px against the pinned `ExpanderMinHeight` 48) and the page body is a plain `QScrollArea`, so `ExpanderContentBackground`, the 16 px `ExpanderContentPadding` and the bottom corners cannot be painted from the style. Mechanism evidence: `expanderHeaderUsesPinnedGeometry` (Light/Dark x Standard/Compact, RED against the base style: surface everywhere, no card/stroke/corner) asserts card and stroke pixels, corner geometry, 16 px text inset, chevron box bounds and the E70D/E70E mirror; `headersShareOneCardAcrossPages` guards the Qt per-button palette recolor that made the three headers composite onto different leftover tones; `headerCornerCutoutsStayOnBodySurface` (issue #189: unwanted dark/light pixels in the rounded corners) renders the collapsed and expanded header over a body tone distinct from `t.surface` and asserts every rounded-corner cutout keeps that body tone (RED pre-fix: the square surface underlay painted `t.surface` into the cutouts) while the card fill and stroke pixels inside the arc stay pinned; `chevronRotatesWithCurrentPage` changes the current page on a live QToolBox and asserts the header property passes through a mid-flight value while the painted glyph is between the two rest inks, then lands on the E70E mirror (rotation 0→180, expand 0.333 s / collapse 0.167 s, the SettingsExpander timings). Note the seam: `QToolBoxButton::paintEvent` passes the toolbox, not the button, as the style widget, so the renderer reads the per-header property from the painter device. The two Qt-owned shortfalls above stay shortfalls. |
| `QGraphicsView` / `QGraphicsScene` viewport | ScrollViewer hosting a Canvas (layout primitives, no control template) | Not covered for scene items; consistency extension for viewport chrome only | partial — viewport-chrome evidence added 2026-12-11; scene items remain not covered | Qt owns the scene graph, item painting, hit testing and zoom. Pinned [ScrollViewer_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/ScrollViewer_themeresources.xaml) shows a Border/Grid that hosts ScrollBar children with a transparent `ScrollViewerScrollBarSeparatorBackground`; it supplies no item visuals. [Canvas](https://learn.microsoft.com/en-us/windows/windows-app-sdk/api/winrt/microsoft.ui.xaml.controls.canvas) is a layout primitive with no visual template. `viewportInsideCardKeepsCardFillOverComposited` and `bareViewportRevealsMaterialOverComposited` cover only the generic QAbstractScrollArea viewport recipe (card fill retained inside an opaque card, material revealed on a bare window) and the mapped 12 px scrollbar extent, each paired with token/geometry asserts. No QStyle entry paints scene items, so no WinUI fidelity claim for scene content. |
| `QColumnView` | ListView rows with DividerStrokeColorDefault column separators | Semantic variant (QListView rows) + consistency extension (column divider) | partial — mapping declared 2026-12-11; no live column-resize pass | Qt keeps cascading columns, selection and keyboard navigation; row paint inherits the `QListView`/ListView row. The divider maps to the pinned `DividerStrokeColorDefaultBrush` (Light `#0F000000` / Dark `#15FFFFFF`) already recorded for menu separators in `observations.md`. No WinUI control has cascading columns, so the divider is an extension, not an official template. |
| `QMdiArea` / `QMdiSubWindow` | WinUI TitleBar metrics (32 px header, 16 px glyphs) for the subwindow header; TabView for tabbed subwindows; card surface for subwindow frames (no WinUI MDI) | Compound behavior + consistency extension | partial — header implemented 2026-12-12 and verified against Designer's `-style windows11` output 2026-12-13 (issue #275, PR #298); floating, cascade, minimize-to-area and tabification behavior stay Qt-owned | WinUI has no MDI host. Pinned [TabView_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/TabView/TabView_themeresources.xaml) supplies the tab strip when Qt tabifies (existing TabView row, unchanged); the floating header reuses the pinned card fill/stroke tokens from the `QGroupBox` row. Header decomposition (Qt `CC_TitleBar`, `QStyleOptionTitleBar`): `SC_TitleBarSysMenu` — 24 px leading slot inset 2 px from the left edge (centering the 16 px window icon at +5 px like Windows 11: live `windowIcon()`, then the application icon, then Qt's bundled fallback logo), Qt shows the system menu on press, no fill state; `SC_TitleBarLabel` — from 16 px past the icon (37 px from the edge with the sysmenu slot, 16 px without) to the first trailing button, drags the subwindow and double-click toggles maximize (Qt-owned), caption text in the painter font Qt sets (CaptionTextBlockStyle metrics), elided by Qt against this rect; trailing buttons in base order ContextHelp, Min-or-Normal, Max-or-Normal, Shade-or-Unshade, Close — presence follows the Qt base rules from `titleBarFlags`/`titleBarState` — each a caption-width slot (46 px buttons / 42 px close in Standard, 34/32 in Compact) contiguous from the trailing edge, full header height, square subtle fills, except Close, which is flush at the trailing edge with the Windows caption red (hover/pressed, white glyph, clipped cleanly to the rounded top-right corner) per issue #275. `CC_MdiControls` (maximized subwindow buttons in the menu-bar corners) reuses the same button paint across equal slots. `PE_FrameWindow` is owned only for `QMdiSubWindow` (card surface + 1 px `CardStrokeColorDefault` outline, window radius 8, Source-erased and veiled over a live backdrop); `SH_TitleBar_NoBorder` returns 1 (matching `QWindows11Style` / `QWindowsVistaStyle`) so the header paints directly to the subwindow edges without a 4 px border band, hosted `QMdiSubWindow`s disable `autoFillBackground` so the antialiased outer corners reveal the `QMdiArea` background cleanly without extra layers, and no `SH_WindowFrame_Mask` is set: the 4 px frame width (`PM_MdiSubWindowFrameWidth`) already keeps opaque child widgets inside the bottom 8 px arcs, so the frame's antialiasing is never chopped by a 1-bit region. Metrics: `PM_TitleBarHeight` 32 Standard / 24 Compact like the dock header (large fonts grow), `PM_TitleBarButtonSize` 32, `PM_TitleBarButtonIconSize` 16, `PM_MdiSubWindowFrameWidth` 4. Inactive subwindows use the deactivated foreground (`TextFillColorTertiaryBrush`). No official-template claim; OS caption buttons remain DWM-drawn. |
| `QFileDialog` | FileOpenPicker / FileSavePicker (Windows.Storage.Pickers) | Not covered for the OS picker; ContentDialog surface for Qt-owned chrome | not covered — mapping declared 2026-12-11 | WinUI delegates file choice to [system pickers](https://learn.microsoft.com/en-us/windows/apps/develop/files/using-file-folder-pickers), which have no QStyle entry point. Qt's own dialog surfaces map through the ContentDialog row. No picker parity is claimed. |
| `QColorDialog` | ColorPicker | Direct (ColorPicker) + ContentDialog host | partial — mapping declared 2026-12-11; no spectrum/slider paint contract | Pinned [ColorPicker.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/ColorPicker/ColorPicker.xaml) and the official [Color Picker guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/color-picker). Qt keeps its spectrum and spin boxes; only the host surface inherits ContentDialog. No pixel claim for the spectrum. |
| `QFontDialog` | No WinUI font picker; ContentDialog + ComboBox/ListView composition | Consistency extension | not covered — mapping declared 2026-12-11 | Microsoft's control set has no FontPicker. Family, style and size controls inherit the existing ComboBox, ListView and TextBox rows inside a ContentDialog surface. No official template is claimed. |
| `QInputDialog` | ContentDialog + TextBox | Direct composition (ContentDialog + TextBox) | partial — mapping declared 2026-12-11; lifecycle states stay in the ContentDialog row | Pinned [ContentDialog_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/ContentDialog_themeresources.xaml) and [TextBox_themeresources_perf2026.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/TextBox_themeresources_perf2026.xaml). Qt keeps input semantics; the style owns surface, focus edge and command row through existing rows. |
| `QProgressDialog` | ContentDialog + ProgressBar | Direct composition (ContentDialog + existing `QProgressBar` row) | partial — mapping declared 2026-12-11 | Microsoft has no separate ProgressDialog template. Qt keeps cancel/modality semantics; bar paint inherits the `QProgressBar` row and the host inherits ContentDialog. |


The backdrop row is reopened again on 2026-09-28: the live Dark/Standard Gallery
retains old card images after Mica ON → OFF, and a repeated cycle leaves the
Controls viewport black instead of restoring the opaque dark surface. Switching
to Light after OFF preserves that black gap and reintroduces ghost images.
The existing offscreen lifecycle tests do not cover this native transition.
The targeted native test `backdropDisableRestoresOpaqueContent` now checks
opaque surface restoration, palette ownership, Dark → Light refresh, repeated
toggles, and scrolling. The live Gallery sequence was rechecked after the
fix; broader compositor configurations remain partial coverage.

### Reopened evidence — Mica card surfaces (2026-10-03)

Two user-confirmed defects from the side-by-side capture review reopen the
backdrop row above and the `QGroupBox`/`QTabWidget` rows; mapping and tokens
are unchanged, the card recipe is what moved.

1. **Collections card had no veil.** In NONE mode the tab-pane/list card
   paints an opaque card with a `t.surface` gap; under Mica the whole card
   region probed alpha 0 because `syncContentSurfacesForBackdrop`
   transparentized the `QTabWidget` + pane links and `PE_FrameTabWidget`
   followed recipe 2 (erase-means-transparent, hairline only). The recipe is
   now 1 for the tab card: erase-then-fill with `veiledCard(t.layer)` (the
   group-card token), while `QTabWidget` and its pages join
   `keepOpaqueContainer` so the sync never arms them; the island gap stays
   alpha 0. Mechanism test `tabPaneCardVeilsOverComposited` was added RED
   (pane canvas alpha 0 instead of the veiled card tone) before the fix.
2. **Children Source-clear the group-card fill.** Viewport/editor/splitter
   children inside a card were transparentized (zero-alpha Window +
   `WA_StyledBackground`), so Qt dispatched `PE_Widget` and the erase branch
   punched holes through the `veiledCard(t.layer)` fill painted moments
   earlier (visible after scrolling the Dialogs page). The slider/scrollbar
   card guard is generalized into the shared `insideOpaqueCard` walk in
   `winui3helpers_p.h` (structural: the card keeps its fill even when its
   Window role inherits the island's zero alpha), applied to the `PE_Widget`
   erase path and to the scroll-chain/bare-container sync. Mechanism test
   `groupCardChildKeepsCardFillOverComposited` was added RED (card canvas
   cleared to alpha 0 under the viewport erase).

The slider row's guard note above stays accurate; the guard is now shared
instead of private to `winui3complex_rangecontrols_p.cpp`. Existing recipe
assertions were re-scoped, not weakened: `tabPaneLinkTransparentizesWhileCard
StaysOpaque` encoded the defective transparent-pane recipe and was renamed to
`tabPaneCardLinksStayOpaqueWhileIslandSharesMaterial`.

## P1 and structural closure ledger

### Reopened evidence — shell nav pane veil (2026-10-06, reversed same day)

Side-by-side scan (dark/light `page-0`, y=400) shows the NONE nav column as a
tonal pane (dark #272727 / light #F9F9F9) separated from content by a
window-paper gap channel, while Mica leaves pane and gap uniformly alpha-0:
no pane contour survives (reviewer: "le bord du panneau", thrice-marked).
There is no 1px separator stroke in NONE to preserve — the contour IS the
tonal column — and a recipe-1 veil was built for it first (flatten-matched,
then card-like for live visibility). The reviewer rejected every added
background on sight ("fond dégueulasse", "mica uniforme"): surfaces whose
NONE background is implicit must show the bare material, period. The veil
(plus the palette-preview veil) was reverted the same day; both stay
recipe 2. The relational rule stands clarified: no NEW tonal step versus
the live parent. In-card samples are unaffected (card veil). Chrome around
it (menu bar, status bar, title) stays recipe 2. Mechanism evidence: shell
alpha-0 asserts restored, `palettePreview` transparent-design asserts (bare
strip/corner alpha 0, children keep their own fills, no veil arm).
Full-page snapshot baselines shift back; re-approval required.

### Reopened evidence — ComboBox popup outer geometry (2026-10-02)

The direct ComboBox/ComboBox-item mappings are unchanged, but their geometry
evidence is reopened: live Standard/Compact density popups have a larger lower
band than QMenu and split-button menus. Row-height tests do not establish the
full popup layout. `comboPopupOuterGeometry` checks exact 4 px outer bands,
complete visible rows, zero unnecessary scrolling, first-show height and
reopen stability in Light/Dark × Standard/Compact with two/three items and
initial selections 0/1. QMenu geometry and the pinned 40/32 px row sizes remain
outside this correction's scope.

RED: `build/combo-outer-red.txt` fails all 16 cases on first-open height
(80 instead of 88 for two Standard rows), with scrollbar maximum 1 and a
10 px scroller consuming viewport space. Installing the inset at polish,
before Qt's size negotiation, repairs this. Native validation then rejected
the old Show-only +8 px workaround (`build/combo-outer-windows.txt`, 16 failures);
removing that resize repairs the excess bottom space without changing tokens.
Final native/offscreen matrix passes all 16 cases across three opens each;
`comboPopupSurface` now also asserts exact outer/viewport geometry and captures
the native popup through PrintWindow (`build/combo-outer-native.png`).

The rebuilt Gallery DLL matches the library (SHA256 starts `186A1D16809F4BD8`).
Live local density/theme flyouts were replayed in System/Dark and Light,
Standard/Compact, including mouse selection, Escape and Up/Enter selection;
the extra band is no longer observed. This is not an official side-by-side
Verified pass. Release configure/build and all 23 domain suites pass. Full
CTest is 53/54: only the pre-existing strict RGB baseline mismatch remains
(dark-combo-popup, 6804 differing pixels, max delta 12). All 66 deterministic
captures are byte-identical to the pre-fix PoC captures, so no out-of-scope
visual change or baseline replacement was claimed at that time.

Superseding integration evidence, 2026-10-12: the popup sizing fix is committed
and the user-approved reference is now 70 frames, including Palette Lab.
Official Qt 6.11.1 Release passes 59/59 CTest and all 26 domain binaries;
the native outer/viewport assertions below remain intact. The former
selected-row background discrepancy was reviewed and the user retained the
accent marker alone at rest, with the fill on hover/keyboard traversal.
Earlier counts and DLL hashes above are historical evidence, not the current
release gate. No mapping, token or Verified status is changed.

### Reopened evidence — ComboBox popup row surface (2026-10-16)

Live defect: every ComboBox popup showed a lighter horizontal band at its top
and bottom; menus were unaffected. Measured on a live popup (offscreen probe,
same palette and geometry as the Gallery): the 4 px container margins read the
single flyout tint layer (alpha 178 Dark, flattened #1f1f1f), while the item
view area read alpha 232, i.e. the same 178 tint stacked twice (#282828). The
owner of the second layer is Qt, not the style: with `SH_ComboBox_Popup` = 1 Qt
installs `QComboMenuDelegate`, whose `paint` fills every row rect from the
palette Window role before it asks for `CE_MenuItem` (qcombobox.cpp). That role
is the same translucent flyout tint `PE_PanelMenu` already laid over the whole
popup rect, so each row stacked the surface a second time; `QMenu::paintEvent`
lays no per-row fill, which is why only combos drifted. The concurrent
popup-grant hardening (readback-confirmed grant, opaque fallback convergence)
is unrelated to this symptom and stays.

Fix: the combo row branch of `drawMenuItemControl` now Source-replaces its own
row rect with the SAME palette Window role (deliberately unclipped: clipping to
the row's rounded corners would round every row seam and keep the double layer
in the corner slivers), so a row and the container margins agree on exactly one
surface layer in both the composited and the opaque recipe. No token, geometry
or menu-row change: menu rows keep their recipe-3 `clearForBackdropFill` pill
path, and the hover pill still composites over the single layer.

Mechanism evidence: `comboRowKeepsSingleFlyoutSurfaceLayer` builds the two
upstream calls (container `PE_PanelMenu` over the whole popup rect, then Qt's
row fill and `CE_MenuItem` with the `QComboBox` as style widget) and asserts one
layer on the margin row and on the row body and its extreme corners, paired
with the `popupSurfaceColor` token and the `0,4,0,4` container margin geometry.
RED before the fix: row alpha 232 vs the expected 178. Local re-measurement
after the fix reads 178 on the margins and on every row. Live confirmation,
2026-10-17: the user reopened combo popups in the running Gallery (build-gallery
at `156b3f5`, DLL 19:50:58) and reports the top/bottom bands gone; the row is
verified again.

### Reopened evidence — Mica palette registry traversal (2026-10-01)

The Dark/System Gallery crashed on Mica activation in `refreshOwnedPalettes`.
A synchronous `PaletteChange` can polish new children and mutate the palette
owner registry while it is being traversed. `ownedPaletteRefreshSurvivesOwnerRegistration`
reproduces that mechanism with a calendar and newly polished labels: RED access
violation, then GREEN after both refresh phases use a stable `QPointer` snapshot.
The top-level SystemBackdrop mapping is unchanged; repeat the live activation,
disable and theme-switch sequence before claiming verified coverage.

Local PoC gate on 2026-10-01: Release configure/build, 53/53 CTest and all
23 current non-native domain executables pass. The installed plugin also
loads in an independent client linked only to Qt. Live Gallery Mica ON → OFF
→ Light restores readable opaque content without the observed crash/ghosts.
This is limited local evidence, not a Verified promotion.

Commit validation on 2026-10-02 initially returned 52/53 CTest:
`backdropDisableRestoresOpaqueContent` failed at its initial desktop sample,
before enabling Mica, with denied foreground focus and a wallpaper-only
Gallery capture. The subsequent interactive-desktop rerun passes 53/53 CTest
and 23/23 current non-native domain executables without changing assertions.
The user confirmed Gallery validation and authorized the remaining commits;
this does not establish full official WinUI parity or promote rows to Verified.

The native opaque-restoration fixture now stays above unrelated windows while
sampling the desktop. The previous Light #F0F0F0 versus #F3F3F3 failure came
from the official Gallery's DWM shadow crossing the probe: simultaneous
PrintWindow/Qt captures were #F3F3F3, and the same assertions passed without
that shadow. Keeping the fixture topmost preserves every color/palette/scroll
assertion and avoids accepting external shadow ink as control output.
Explicit AutoSuggest PrintWindow capture passes both themes; its four native
keyboard rows still skip when Windows denies OS foreground focus.

### Reopened evidence — NavigationView palette lifecycle (2026-09-20)

Mapping, tokens and geometry are unchanged. Live standalone Gallery reproduced
System/Light → Mica on → Dark → Mica off leaving a light navigation background
and dark text. `navigationBackdropThemeRestore` reproduces the stale Text role
(#E4000000 instead of #FFFFFFFF), before the navigation fix, in
`build/navigation-theme-red.txt`. The two existing mechanism assertions also
fail unchanged in `build/navigation-fix-red.txt`: inherited palette ownership
is lost, and the top-level material alpha is overwritten on enable.

The owned-palette refresh now delegates temporary navigation palettes to their
existing state owner, preserving saved inheritance and rebasing style-owned
saved colors. The main-window refresh preserves applyBackdrop's alpha while
refreshing theme RGB. No existing assertion was removed or changed.
Release configuration/build pass. All 23 current split domain executables pass,
including NavigationView 13/13 (`build/navigation-domain-logs`); the leftover
pre-split `winui3style_tests.exe` is not a current CMake target and its stale
results are not acceptance evidence. Live rebuilt Gallery replay of the same
Light/Mica/Dark/disable sequence restores dark navigation with readable white
text; library and deployed demo DLL SHA256 both start `EA3F54B3BFC04DC1`.
The first full CTest run passed 51/52 (including strict snapshot matrix and
source/Designer contracts). The native rerun identified `comboPopupSurface`
first-paint alignment as its remaining failure; isolated runs with both the
preserved pre-fix DLL and rebuilt DLL then passed 3/3. This does not establish
the cause of that intermittent failure. No Verified promotion is made.
Final complete CTest rerun: **52/52 passed**, including the standard native
suite (84.63 s), in `build/navigation-final-ctest-rerun.txt`. The opt-in
AutoSuggest capture test still requires its explicit capture environment;
its default CTest result is not additional live evidence.

### Reopened evidence — AutoSuggestBox resolved row frame (2026-09-19)

Mapping and tokens are unchanged. `autoSuggestResolvedFramePreservesRgb` adds
12 renderer cases: Light/Dark × Standard/Compact × rest/hover/leave. Real popup
construction establishes the completer association and inherited density; direct
painting then supplies the already-resolved flyout RGB with the composited tint
alpha. This is a renderer contract, not proof of a native material grant.
The exact row-edge oracle rejects both opacity loss and a second color lift.
RED: `build/autosuggest-resolved-rgb-red.txt`, 12 failures, zero skips. Rest/leave
produce Light #FFFFFF instead of #FCFCFC and Dark #383838 instead of #2C2C2C;
hover produces alpha 242/178 instead of 255. Existing assertions are unchanged.
Earlier draft logs (`autosuggest-rgb-red.txt`, `autosuggest-rgb-lifecycle-red.txt`)
include incomplete association/density fixtures and are not acceptance evidence.

Live Gallery inspection at commit facba49 with the pinned official Gallery 2.9.3
did not reproduce the historical gross smear during the inspected hover sweeps.
The separate native run of `autoSuggestCompositedHoverRebuildsRowFrame` stops at
its opaque initial-Base assumption (actual alpha 242); its offscreen simulation
still failed at hovered-frame alpha before the fix. Desktop access subsequently
resumed: the Dark Gallery popup was visibly lighter than the official popup.

2026-09-20: both AutoSuggest paint paths now use the existing `withAlpha(Base,
255)` helper; no second `popupSurfaceColor` lift, token change, geometry change,
or calendar/ComboBox/menu policy change. Full ComboBox domain GREEN:
`build/autosuggest-combobox-green.txt`, 25 passed, zero failures/skips. This
includes all 12 new cases and the unchanged pre-existing assertions.

The opt-in `winui3style_autosuggest_native_tests` instantiates the real Gallery
and uses shared `nativeWindowFrame` (PrintWindow). Run with
`QT_QPA_PLATFORM=windows`, `WINUI3STYLE_DISABLE_ANIMATIONS=1`, and
`WINUI3STYLE_AUTOSUGGEST_CAPTURE_DIR=<output-directory>`. It captures the main
window and popup rest/hover/leave in Light/Dark, records DPR/palette/effective
material, and asserts delivered hover ink. Qt's QWidget mouseMove overload only
warps the cursor, so the fixture also routes a QWindow move; cursor coordinates
alone were insufficient evidence. The native resize border is included in the
frame dimensions. Early capture-fixture drafts are not acceptance evidence.

Final before/after evidence: `build/autosuggest-native-{before,after}-qpa`, logs
with the same prefix, 4 passed/zero failures/skips each. Before uses preserved
DLL SHA256 `1C0B683FE46CC8EB8F8E0CC268AF8959E48DFFDC33F9739F4EEA3592111D1C0F`;
after uses `6EB62A1C7BAD5B535F4FD91658D0AA235682898C7D486290987A539E6B692F4D`.
DPR is 1; popup effective material is Composited (2). The main-window material
is off in this fixture. Both main-window captures outside the popup scope are
pixel-identical (0 differing pixels, RMS 0). A preliminary Dark caption drift
was confined to the native title bar and disappeared after fixture settling;
the final comparison does not exclude that region. No Verified claim follows
from these captures; the standalone replay is recorded below.

The final native RGB assertions also reproduce the defect with the preserved
old DLL: `build/autosuggest-native-before-rgb.txt` has two failures (Light edge
#FAFAFA vs #FCFCFC; Dark #383838 vs #2C2C2C). The same fixture with the repaired
DLL passes 4/4 without skips (`build/autosuggest-native-after-rgb.txt`). Captures
are in the corresponding directories without `.txt`; both main-window frames
again compare with 0 differing pixels. Release configuration/build passes.
Full CTest: 51/52 passing (`build/autosuggest-final-ctest.txt`), with only the
pre-existing NavigationView failures remaining (`navigationDelegateLifecycle`
and `navigationBackdropDisableRepaintsOpaqueAfterRestore`). All 23 offscreen
domain executables were rerun: 22 pass, NavigationView retains those two failures
(`build/autosuggest-final-domain-logs`). Source/Designer contracts and the full
snapshot matrix pass; the standard native suite passes. The opt-in capture
suite was run explicitly above, not inferred from its default skipped cases.
After desktop unlock, the rebuilt standalone Gallery was replayed with Mica on
in System (currently Light) and explicit Dark: focus the actual AutoSuggest
editor, type `a`, hover Beta then Gamma, and observe Beta return to the uniform
rest surface without retained hover ink. Both themes passed this live sequence.
The demo remains open on the Dark popup. This limited replay does not promote
the coverage row to Verified. The previously blocking NavigationView failures
are now repaired by the separate palette-lifecycle batch above.

### Reopened evidence — native caption after backdrop disable (2026-09-19)

The existing top-level SystemBackdrop mapping and runtime theme contract remain
unchanged; their caption lifecycle evidence is **partial**. Live Gallery sequence
Dark → Mica on → Mica off → Light leaves a dark caption over light content.
`captionThemeAfterBackdropDisable` reproduces four Light/Dark sequences, including
a theme change while the material is enabled. RED: `build/caption-theme-red4.txt`,
four failures, zero skips. It checks native immersive-dark state plus PrintWindow
caption pixels against the same-state Window palette; caption/text DWM attributes
are set-only, so earlier getter-based drafts are not acceptance evidence.
The fix keeps disabled-backdrop captions in the theme refresh and resolves their
color from the current theme, not the saved pre-backdrop palette. GREEN:
`build/caption-theme-green.txt`, 6 passed, zero failures/skips. Gallery replay of
Dark → Mica on → Mica off → Light now restores the light caption. Loaded and built
DLL hashes match `1C0B683FE46CC8EB8F8E0CC268AF8959E48DFFDC33F9739F4EEA3592111D1C0F`.
Release build and snapshot matrix pass; full offscreen CTest retains the three
pre-existing failures (combobox, navigation, source-contract test-size gate).
Full native CTest passes (85 s); combined result is 47/50 CTest entries passing.
The 22 offscreen domain executables were also rerun: 20 pass, with the same
combobox/navigation failures (`build/theme-fix-domain-logs`).
This does not promote either mapping to Verified.

The following items are required regression contracts, independently of the
per-control live-verification status above:

| Audit item | Implementation evidence | Regression evidence |
|---|---|---|
| Read-only TextBox actions | only Qt's private clear affordance is suppressed; action-backed buttons are untouched | `readOnlyActionRestoration` |
| Indeterminate progress repaint | style-owned 16 ms timer runs only for `minimum == maximum`, stops for determinate and is deleted by `unpolish()` | `progressAnimationAndOrientations` |
| Animation preference gate (#52) | `Style::animationsAllowed()` = explicit `WINUI3STYLE_DISABLE_ANIMATIONS` opt-out OR the effective Windows `SPI_GETCLIENTAREAANIMATION` preference (the signal behind Settings → Accessibility → Visual effects → Animation effects and WinRT `UISettings.AnimationsEnabled`); `SPI_GETUIEFFECTS` and `MinAnimate` are not the client-motion signal. Cached with the appearance values and invalidated by the native watcher/15 s watchdog, so a runtime setting change is observed within the cache slice. Non-Windows and a failed native query keep motion enabled; the env var always wins | `animationsAllowedFollowsSystemPreferenceAndOverride`, native `animationPreferenceFollowsWindowsSetting` (flips the real SPI value with restore, both preference states plus opt-out), and `visibleProgressTracksMotionPreference` (an already visible indeterminate bar stops and resumes on appearance refresh) |
| Non-left slider input | style press state, tooltip and absolute-set policy are left-button-only | `rtlGeometryAndHitTesting`, `sliderDragInteraction` |
| Extreme slider ranges | tick arithmetic is `qint64`, capped to at most about 100 intervals and has an overflow-safe terminal condition | `sliderExtremeRangeTicks` |
| AnimatedStack effects/lifecycle | application effects are never replaced; snapshot/effect cleanup survives reversal, removal and hide/reopen | `animatedStackEffectsAndInterruption` |
| Polish symmetry | palettes, autofill, hover/opaque attributes, margins, spacing, list spacing, navigation delegate/mouse tracking, timers and role properties are restored; a font explicitly set by the application after style polish survives unpolish while the style-owned default restores the pre-style font | `styleMutationRestoration`, `applicationFontOverrideSurvivesUnpolish` |
| Accent role separation | selection uses `SystemAccentColor`; control AccentFill uses the theme-specific ramp role; text-on-accent has separate theme roles | `palettes`, `runtimeAppearanceAndDialogLifecycle` |
| Palette-owned glyphs | Fluent glyphs are explicit foreground masks; arbitrary application icons retain their colors | `buttonToolButtonAndIconContracts` |
| Icon-font fallback (#22) | Keep Segoe private-use glyphs when present; without Segoe, use vector paths for simple marks/arrows/chevrons and system-font Unicode for complex symbols; menu submenu arrows share the same policy. Status partial pending Linux live comparison and pinned per-glyph references. | `simpleMarksUseVectorFallback`, `complexSymbolsUseUnicodeFallback`, `iconFallbackResolution` |
| Covered-style fallbacks | debug assertions reject covered primitives, controls and complex controls that reach `QCommonStyle`; covered content sizing is explicit | all render/state tests plus deterministic snapshot matrix |
| RTL and hit testing | ComboBox, menus, GroupBox, ToolButton, Slider, tabs and headers use visual geometry and direct hit testing | `rtlGeometryAndHitTesting`, `buttonToolButtonAndIconContracts` |
| Check/radio reverse motion | fill, check path and radio dot all consume the animated progress in both directions | `checkboxAndRadioUncheckMotion` |
| Navigation model lifecycle | delegate reconnects to replacement model and selection model and resynchronizes on scroll | `navigationModelReconnectAndScroll` |
| Dialog lifecycle | Reopened 2026-11-14: application-wide style replacement must defer disposal of Wizard and ContentDialog footer surfaces until Qt completes its `allWidgets` snapshot; opacity-only show motion avoids layout geometry changes; hide/reopen clears animation state | `runtimeAppearanceAndDialogLifecycle`, `contentDialogContract`, `applicationStyleReplacementQueuesDialogFooterDeletion` |
| Runtime theme/accent | System mode follows the platform color scheme, not the style-owned application palette (which only reports the theme the style last applied); the system scheme/accent watcher refreshes the style-owned application palette, owned palettes, open windows and opaque popups; an application palette explicitly replaced after polish is retained through theme changes and unpolish, including a child editor | `runtimeAppearanceAndDialogLifecycle`, `applicationPaletteOverrideSurvivesThemeAndUnpolish`, `systemModeFollowsPlatformSchemeOverStyleOwnedPalette`, `platformSchemeOutranksStyleOwnedPalette`, native `dialogThemeUpdate`, `comboPopupContract` |
| Wrapped application style palette | a `QProxyStyle` wrapping `WinUI3::Style` rewrites the application palette from `polish(QPalette &)`; the install and every theme/accent refresh run the standard palette through the application style's own polish hook, so a wrapper's `QPalette::Highlight` / `HighlightedText` tint reaches `Tokens::selectionAccent` and the painted selection instead of being replaced by the bare standard palette | `proxyStylePolishTintReachesApplicationPalette`, `proxyStylePolishTintReachesSelectionMarker`, `proxyStylePolishTintSurvivesThemeAndAccentRefresh`, `applicationHighlightOverrideDrivesTokens`, `applicationHighlightOverrideDrivesSelectionMarker` |
| Popup first frame | ComboBox selection/scroll are prepared before presentation; MenuFlyout insets are installed before its first size negotiation | `comboPopupContract`, `menuSizingContract`, native `comboPopupSurface` |

Rows marked `partial` or `not covered` are explicitly not claims of complete
WinUI fidelity. The audit must either close their missing states or narrow the
project's public coverage claims.

2026-10-26 CI repair: the existing content/card/navigation mappings explicitly
consume `PE_Widget` when no material paint applies, preserving Qt's no-op
background primitive instead of reaching the covered-path assertion. Debug
reproductions: `navigationSingleSnapshotRestoreOrder`, `micacard_unit`, and
`galleryThemeSwitchWhileGrantedThenDisable`. No mapping or Verified promotion.
The application lifecycle contract also keeps an uninstalled style's theme and
accent setters from refreshing unrelated application widgets
(`uninstalledStyleDoesNotRefreshApplication`); installed widget owners retain
their existing refresh path.

## Coverage backlog

Follow-up candidates, not coverage claims. Remove an item once it has a mapped
row above; never promote a candidate from a green test alone.

- Source-audited rows are tracked in their own rows, not here: `QScrollBar` is
  Verified from the 2026-11-22 maintainer pass; `QSplitter` and
  `QDialog`/`QMessageBox` gained live checks against installed Gallery 3.0.4.0
  on 2026-12-11 (the Gallery exposes no plain ScrollBar page, only
  `AnnotatedScrollBar`; no WinUI Splitter control exists). Remaining row-level
  states stay partial, so no Verified promotion follows from that check alone.
- Formerly unmapped families now have mapping rows above, declared 2026-12-11
  before any implementation: `QGraphicsView`, `QColumnView`,
  `QMdiArea`/`QMdiSubWindow`, and composed non-native `QFileDialog`/
  `QColorDialog`/`QFontDialog`/`QInputDialog`/`QProgressDialog`. A mapping is not
  an implementation or fidelity claim (METHODOLOGY section 1). `QFontComboBox`
  and `QUndoView` remain absent: the subclass audit above shows they inherit
  their mapped paint from `QComboBox` / `QListView`.
Qt tab labels retain Qt mnemonic semantics on the TabView surface (#222): `&Reports` displays “Reports”, while `&&` displays a literal ampersand.
