# Control coverage ledger

## Plain dialog theme refresh (2026-12-19)

The ContentDialog mapping remains limited to `QMessageBox` and explicitly
opted-in `QDialog`; ordinary dialogs must retain their own layout. A live
Gallery-hosted plain dialog changed minimum size and margins on a theme switch.
`plainDialogRetainsLayoutOnThemeSwitch` covers the mechanism. ContentDialog
coverage remains partial pending the full live comparison.

Status meanings are defined in `METHODOLOGY.md`: `Verified` requires live
mouse, keyboard, theme and motion evidence; tests alone raise a row only to
`source-audited`. `partial`/`not covered` rows claim no complete WinUI
fidelity. Values live in `src/lib/winui3tokens_p.h` and
`docs/winui-2.4/observations.md`; this ledger keeps only mapping, status,
pinned source, token names and test names.

## ComboBox quick-release motion (2026-12-19)

The existing ComboBox mapping is unchanged. A Gallery-hosted native probe
showed a quick click freezing an in-flight hover animation at 0.84.
`quickComboReleaseKeepsHoverAnimation` covers the independent animation
lifecycle; live official Gallery motion comparison remains pending.

## Designer tree editor double-draw (2026-12-13)

Mapping unchanged (item-view rows); defect fix in `CE_ItemViewItem`, not a new
mapping. A persistent editor over a non-editable Designer cell doubled its text
(delegate text painted underneath). Fix: `ItemViewEditorTracker` tracks editors
for every `QAbstractItemView` and suppresses display text under a tracked
editor. Evidence: `treeEditingPaintContract` RED→GREEN
(`tableEditingPaintContract` still passes); live Designer replay 2026-12-13
paints once. Rows keep current status pending live WinUI comparison.

## Stock subclass audit: QFontComboBox and QUndoView (2026-12-09)

`QFontComboBox` is a `QComboBox`, `QUndoView` a `QListView`, so style paths
apply unchanged. Evidence: `winui3style_subclasses_unit`
(`tests/tst_winui3subclasses.cpp`, Standard/Compact) — mapped frame/arrow,
pixel-identical closed surface, `0,4,0,4` popup margins, 40/32 px rows with 3
px accent marker. Limitation: font-combo popup rows are Qt's private
`QFontFamilyDelegate` (never calls QStyle); fixing them would need a
delegate/widget replacement, excluded by the no-custom-widget rule. Status:
source-audited; font popup rows a documented Qt-owned hole.

## QStyle parity pass against qlementine (2026-12-08)

`oclero/qlementine` `dev` @ `ed5dafb` read as an implementation clue only
(METHODOLOGY §2); adopted behaviour is pinned to Microsoft sources, not copied
where it disagrees with WinUI.

### Fluent layout metrics (consistency extension)

`PM_Layout*` has no WinUI equivalent: consistency extension, not an official
template. From Microsoft's [spacing
guidance](https://learn.microsoft.com/windows/apps/design/style/spacing):
spacing 8, content margin 12, window gutter 24 epx (the sub-640 epx case is
inexpressible in one Qt metric). Tokens `LayoutSpacing`, `LayoutContentMargin`,
`LayoutWindowMargin`. Compact: one ramp step down (4/8/16;
`CompactLayoutSpacing`, `CompactLayoutContentMargin`,
`CompactLayoutWindowMargin`) — judgment extension, pinned `Compact.xaml`
defines no gutter. Evidence: `layoutMetricsFollowFluentSpacing` RED→GREEN.
Status: source-audited; maintainer approval of refreshed captures pending.

### Owned style hints (source-audited)

Answered explicitly, not inherited:

- `SH_TabBar_AllowWheelScrolling`=0 — TabView never switches tabs on wheel.
- `SH_ComboBox_UseNativePopup`=0 — style-owned WinUI flyout, not platform-
  native.
- `SH_ScrollBar_ContextMenu`=0 — none in `ScrollBar_themeresources.xaml`.
- `SH_Menu_Scrollable`=1 — `MenuFlyoutPresenter` ScrollViewer
  (`MenuFlyout_themeresources.xaml`).
- `SH_Widget_Animation_Duration` = Fluent normal motion (250 ms,
  `motion.normal_ms`) or 0 when animations are off.

Evidence: `baseStyleContract`. Live scrollbar/menu hint checks remain.

### Tab strip wheel (TabView)

Mapping: `QTabBar` → `TabView` strip (`TabView.cpp`/`TabViewItem.cpp` @
`9f89c2da`), a horizontal `ScrollViewer`: wheel scrolls, never switches;
controller clicks ScrollLeft/Right, preserving Qt scrolling/accessibility.
Middle-click close follows `TabViewItem::OnPointerReleased` (Qt ≥6.11 emits it;
filter provides it earlier). No context menu is synthesized (apps supply the
flyout). Evidence: `tabStripWheelScrollsWithoutSwitching`,
`middleClickRequestsTabClose`. Status: partial; live comparison remains.

### QDial (consistency extension)

No WinUI control: idiom from CommunityToolkit `RadialGauge` (@ `a2fa47ad`), not
a core template. Qt keeps pointer/wrapping/keyboard; QStyle paints. Pinned
(`components/RadialGauge`): −150°…150°, needle 58/5, ticks 6/2, padding 24;
tokens `SubtleFillColorSecondary`, `TextFillColorTertiary`, needle/arc
`AccentFillColorDefault`. No readout (QDial has no text); density-invariant.
Evidence: `winui3style_dial_unit`, `galleryExposesDial`. Status: source-
audited; no official counterpart exists, design acceptance is the maintainer's.

### QLCDNumber (palette/frame extension)

No WinUI counterpart; QLCDNumber paints its own segments, QStyle owns
palette/frame only. `WindowText`=`TextFillColorPrimary`,
`QPalette::Light`/`Dark` fold into inherited `Window`; `CE_ShapedFrame` paints
`ControlStrokeColorDefault`/`ControlCornerRadius`. No template parity claimed.
Evidence: `winui3style_lcd_unit`. Status: source-audited.
## Table palette ownership on theme change (2026-12-19)

The existing item-view and calendar mappings are unchanged. Gallery-hosted
tables, table editors and calendars lost palettes assigned after polish on
Light → Dark; `tablePaletteOverrideSurvivesTheme` checks their
application-owned Highlight and Base roles. Item-view and calendar coverage
remains partial pending broader palette and live comparison checks.


## Issue #119 — text one pixel too low (2026-11-22)

Mapping: `QPushButton`→`Button`, `QComboBox`→`ComboBox`, `QMenu`
item→`MenuFlyoutItem`, `QLineEdit`→`TextBox`. Pinned (@ `9f89c2da`, URLs in
`winui-2.4/manifest.json`): padding pairs in `Button_themeresources.xaml`,
`TextBox_themeresources_perf2026.xaml`, `ComboBox_themeresources.xaml`,
`MenuFlyout_themeresources.xaml`, `TabView_themeresources.xaml` centre content
half a device pixel up — Qt integer rects round this to 1 px, which
button/combo/menu rects missed. Fix: `WinuiVerticalContentCenterOffset`
(`SE_PushButtonContents`, `CE_ComboBoxLabel`, `CE_MenuItem`). Audit:
`CheckBox`/`RadioButton` top-aligned and `ListViewItem` symmetric get no
offset; TabView selected asymmetry and AppBarButton overflow label unchanged.
Tests: `pushButtonLabelUsesWinuiVerticalPadding`, `winui3style_textvertical`.
Status: fixed locally; native replay outstanding, rows stay partial.
## ComboBox sizing cache (2026-12-19)

The existing ComboBox sizing mapping is unchanged. A Gallery-hosted
10,000-row model recorded 20,000 data reads on a cached measurement;
`comboMetricsCacheTracksModelChanges` checks cache hits and model mutation.
Appended, middle-inserted and removed rows update the measurement from per-row
records, and edited rows are remeasured alone; only model reads for new or
changed rows happen. Above 32,768 rows an entry keeps just the longest text and
icon presence, extends on appended rows, and rescans on edits or middle
inserts. `comboMetricsCacheHandlesMiddleEditsAndCap` covers middle inserts,
removals and the capped summary. Popup first-open and live comparison remain
required after sizing changes.

## Density refresh with synchronous child deletion (2026-12-19)

Mapping unchanged. A widget handler can delete a sibling while the style sends
its synchronous style events during a density switch; the child traversal is
now guarded. `densityChangeSurvivesChildDeletion` covers the lifetime
mechanism, reproduced as an access violation before the fix.



## Issue #112 — title / body-strong typography (2026-11-22)

Mapping: Gallery heading label→`TitleTextBlockStyle`, `WinUI3::SettingsCard`
title→`BodyStrongTextBlockStyle`, both generic family (never the `Text`
instance). Pinned `TextBlock_themeresources.xaml` @ `9f89c2da`: Title 28 /
BodyStrong 14, SemiBold 600 inherited from `BaseTextBlockStyle`. Defect: `Segoe
UI Variable Text` lacks Semibold (DemiBold→Bold, 14 px optical size). Fix:
generic `Segoe UI Variable` @600, `opsz` pinned on Qt ≥6.7; fallback `Segoe UI`
where the variable font is absent. Evidence: `winuiTypographyFontContract`.
Status: fixed; full side-by-side outstanding, rows stay partial.
## ComboBox pressed-instance cleanup (#315)

The existing ComboBox mapping is unchanged. Destroying a pressed ComboBox must
not leave press state that affects a replacement at the same address;
`destroyedPressedComboDoesNotAffectReplacement` covers this lifecycle. Live
comparison remains pending.


## Issue #69 — standard pixmap icon audit surface (2026-11-15)

Mapping: `QStyle::standardIcon` resolves covered `StandardPixmap` values to
`WinUI3::Icon` Fluent glyphs; base style only where no exact counterpart exists
(#22 policy). Gallery Icons page shows Qt reference (`windows11` else Fusion)
vs active style per enumerator. Reference: [Segoe Fluent Icons
font](https://learn.microsoft.com/en-us/windows/apps/design/iconography/segoe-
fluent-icons-font) v1.56. Status: partial — 67 exact counterparts, rest base
fallback; a lookalike is not a pairing (e.g. folder E8B7/open E838; Cancel E711
≠ ChromeClose E8BB; dialog Discard shares Delete E74D with `SP_TrashIcon`;
`SP_DriveNetIcon` MapDrive E8CE ≠ HardDrive EDA2; shade/unshade F090/F08E;
`SP_FileDialogListView` GridView F0E2; `SP_ComputerIcon` TVMonitor E7F4 ≠
`SP_DesktopIcon` E7FB). Unmapped: `SP_DirLinkIcon`, floppy, dialog *ToAll*;
`SP_CustomBase` sentinel stays unmapped. Evidence:
`galleryIconsPageListsEveryStandardPixmap`, `trailingGlyphsRenderInk`,
`mappedStandardPixmaps`.
## NavigationView on Mica Alt (2026-12-19)

The NavigationView mapping is unchanged. With both native backdrops granted,
the Gallery-hosted Mica list had Base alpha 0 but Mica Alt retained alpha 128.
`navigationMicaAltMatchesMicaSurface` checks the material surface contract;
official Gallery comparison remains pending.


## Issue #57 — TextBox / NumberBox resting elevation border (2026-11-14)

Mapping: `QLineEdit`→TextBox Direct; `QSpinBox`→NumberBox `InputBox` (stacked
buttons a Qt extension); owner paints the frame, child editor none. Pinned
`TextBox_themeresources_perf2026.xaml`, `Common_themeresources_any.xaml`,
`NumberBox.xaml` @ `9f89c2da`: `TextControlElevationBorderBrush` gradient
(bottom 1 DIP `ControlStrongStrokeColorDefault`, rest
`ControlStrokeColorDefault`, Disabled uniform), unfocused 1 DIP. Focus paint
unchanged. `QTimeEdit`/`QDateTimeEdit` (no calendar popup) inherit the frame.
Status: partial — repaired and locally replayed; official side-by-
side/compositor validation outstanding. See `validation/issue57/`.

## Issue #22 — icon-font fallback mapping (2026-10-29)

Mapping: `WinUI3::Icon` vocabulary consumed by existing QStyle paths (combo
arrows, indicators, dock/dialog actions). Segoe present: keep private-use
glyphs. Absent: vector paths for simple marks, system Unicode for richer
symbols; menu chevrons share the policy. Best-effort fallback, not Segoe
reproduction. Status: partial pending Linux/macOS live rendering and per-glyph
references.

## Issue #28 follow-up — control fill palette roles (2026-10-29)

Checked `QCheckBox`/default `QPushButton` accent fill: a proxy `Highlight`
override propagates to `Accent` only when Accent was left at the standard
value; explicit Accent stays authoritative. Evidence:
`proxyStylePolishTintReachesCheckboxAndDefaultButton`. No promotion; live
comparison outstanding.

## Issue #28 — wrapped-style palette overrides (2026-10-29)

A `QProxyStyle` wrapping `WinUI3::Style` tints `QPalette::Highlight`; selection
accent is `SystemAccentColor` via `Tokens::selectionAccent`. Defect:
install/refresh discarded the wrapper-polished palette. Fix:
`polishedApplicationPalette` routes the standard palette through the
application style's `polish(QPalette &)` hook. Evidence:
`proxyStylePolishTintReachesApplicationPalette`,
`proxyStylePolishTintReachesSelectionMarker`,
`proxyStylePolishTintSurvivesThemeAndAccentRefresh`,
`applicationHighlightOverrideDrivesTokens`,
`applicationHighlightOverrideDrivesSelectionMarker`. Live reporter-proxy
comparison remains.

## Issue #43 — dock title button trailing inset (2026-11-01)

Mapping unchanged; placement fix: `SH_DockWidget_ButtonsHaveFrame`=0 (flat
glyphs), button stack and title text 8 px inside (`PM_DockWidgetTitleMargin`;
`docs/winui-2.4/observations.md`), slots/gutter/RTL preserved. Glyphs:
`PM_SmallIconSize`=12 for `QDockWidgetTitleButton`;
`SP_TitleBarNormalButton`→`WinUI3::Icon::Restore` (E923). Evidence:
`dockTitleButtonsStayFlatAndInset`. Live pass 2026-11-02 confirmed
insets/glyphs; dock row later reopened by #87 (see row).

## Integration review — 2026-10-11

- Editable nav rows (#199): style owns paint/row size, application delegate
  owns editor/commit.
- NavigationView palette ownership after Mica disable reopened:
  `galleryNavigationPaletteFollowsThemeAfterMicaDisable`; paths reuse
  `setBackdropPalette`.
- ComboBox popup rest approved 2026-10-11: accent marker at rest, pill on
  hover/keyboard (retained deviation).
- Calendar captures pinned to the 2026-10-11 fixture:
  `gallerySnapshotPinsAndRestoresCalendarDate`.
- Backdrop reparenting while active reopened:
  `reparentedBackdropSurfacesRestore` (saved state, not ancestry).
- Popup outer geometry: `comboPopupOuterGeometry`; `DropdownContentMargin` at
  polish, Show-time resize removed; `comboPopupSurface` via PrintWindow.
- QMenu on Wayland (#27): QWidget masks, not pixel clipping; first-open
  geometry not claimed fixed.
- Border compositing 2026-11-14: fills inset by stroke extent in
  `controlSurface`/`editorSurface`; `editorElevationBorder`,
  `buttonBorderCompositesOverParentSurface`. Rows keep status; live comparison
  outstanding.

| Qt widget / variant | WinUI mapping | Mapping kind | Current status | Required state evidence |
|---|---|---|---|---|
| `QPushButton` | Button; Qt `flat=true` selects the transparent flat-button visual unless an explicit `winuiControlRole` overrides it | Direct + Qt semantic variant | source-audited; #30 flat-property contract added | Tests `flatPushButtonUsesFlatVisual`, `largeFontControlSizing`, `buttonTextAntialiasesGrayscale`, `buttonTextPaletteRoleIsHonored`; grayscale AA via `paintGrayscaleText`; live WinUI comparison remains |
| `QCommandLinkButton` | Command-link composition | Consistency extension | Verified 2026-11-06 - live Gallery pass on the Dialogs page | Pinned Button template in `winui-2.4/manifest.json`; token `cardRefillTone`; tests `commandLinkPressKeepsContentPosition`, `galleryProbeKeepsCardFillOverComposited`, `disabledInCardButtonKeepsCardToneOverComposited`; consistency extension, no official CommandLink template claim |
| checkable `QPushButton` | ToggleButton | Direct | source-audited | Off/on surface, hover/down, disabled-on and focus paths captured; live comparison remains |
| `QToolButton` / toolbar | AppBarButton / CommandBar | Direct; Qt `autoRaise=true` paints a no-chrome-at-rest surface and the normal Standard frame while hovered | source-audited; autoRaise contract added | Tokens `subtleHover`, `subtlePressed`; tests `autoRaiseToolButtonUsesFlatVisual`, `toolbarToggleCheckedUsesQuietFillWithAccentPill`, `toolbarTogglePillHasThreeCrispRows`, `toolbarToggleReleaseUsesComboPopupDuration`; AppBarButton insets do not transfer to short toolbar buttons; live overflow comparison remains |
| `QToolTip` / tooltip label | ToolTip | Direct | fixed 2026-11-22 — #59 dark border cleared via DWM border attribute; Windows live re-check remains | Pinned `ToolTip_themeresources.xaml` `DefaultToolTipStyle`; tokens `controlSurface`, `t.stroke`, `t.strokeSecondary`, `ControlElevationBorderBrush`; tests `tooltipSurfaceCoversWindowRect`, `tooltipLabelFollowsTemplateMetrics`, `tooltipLifecycleAndReuse`; no Escape dismissal claimed on Qt 6.12 |
| `QLineEdit` | TextBox | Direct | partial — #57 resting elevation border repaired; official comparison remains | Pinned `TextControlBackground` / `ControlFillColorDefaultBrush` (`NumberBox.xaml`, `TextBox_themeresources_perf2026.xaml`); tests `textBoxAndNumberBoxShareCardBackdropOverComposited`, `clearButtonDensityGeometry`, `textBoxStateMatrix`; native official comparison remains |
| `QTextEdit` / `QPlainTextEdit` | RichEditBox | Direct | source-audited | Rest/hover/focus surface, 2 px accent focus edge, text selection and scrolling tested; live disabled, read-only and dark keyboard pass remain |
| `QComboBox` | ComboBox | Direct | source-audited | Pinned `ComboBox_themeresources.xaml`; token `DropDownOverlay`; tests `editableComboArrowHoverSurfaceMatchesDropDownOverlay`, `comboBoxInsideCardKeepsCardFillOverComposited`; live pointer/keyboard comparison remains |
| `QComboBox` popup native corner fringe (2026-11-11) | ComboBox / MenuFlyout acrylic surface, r8 at native HWND DPI (Qt r8 for the raster fallback) | Direct | partial — native DPI mismatch repaired 2026-11-12; prior promotion withdrawn, full parity not claimed | Comparison in `winui-2.4/observations.md` (installed Gallery 3.0.4.0, Light/Dark corners); helper `popupCornerRadius` over `OverlayRadius`; test `nativePopupPaintMatchesCornerDpi`; pinned-2.4 and first-presented-frame parity not claimed |
| `QSpinBox` / `QDoubleSpinBox` | NumberBox inline placement + optional stacked Qt variant | Direct + consistency extension | partial — #57 resting elevation border repaired; official comparison remains | Pinned `NumberBox.xaml`, `TextBox_themeresources_perf2026.xaml` `DefaultTextBoxStyle`; token `ControlFillColorDefaultBrush` / `TextControlBackground`; PlusMinus E710/E738 per [Segoe Fluent Icons](https://learn.microsoft.com/windows/apps/design/iconography/segoe-fluent-icons-font); Qt extension, not an official NumberBox state |
| `QTimeEdit` / `QDateTimeEdit` without calendar popup | NumberBox frame with Qt time/date sections | Consistency extension | partial — inherits issue #57 unfocused elevation-border repair | `CC_SpinBox` owns the full frame; child editor paints no nested border; calendar-popup editors use ComboBox chrome |
| `QCheckBox` | CheckBox | Direct | source-audited | Off/on/indeterminate, hover/down, animated accept and reversal, focus; test `triStateGlyphRevealRestarts` |
| `QCheckBox[winuiToggleSwitch=true]` | ToggleSwitch | Semantic variant | source-audited | Rest/hover/click/drag contract, travel midpoint/reversal, disabled and focus; test `togglePressedThumbPillShape`; dark keyboard pass remains |
| `QRadioButton` | RadioButton | Direct | source-audited | Off/on, hover/down dot sizes (250 ms, interruptible from current progress), discrete PointerOver/Pressed brushes, rapid double-click (`MouseButtonDblClick`) drives the same press transition, group change, disabled, focus; tests `radioPressShrinkUsesNormalDuration`, `radioFastClickInterruptsPressAnimation`, `radioDoubleClickPressesAgain`, `radioStateColorsAreDiscrete`, `radioRapidClickResponsiveness`, `radioDotDpiGeometry`; live Gallery re-check against official WinUI 3 pending |
| `QSlider` | Slider; value popup uses ToolTip | Direct | partial — tooltip border reopened 2026-11-14 | Pinned `DefaultToolTipStyle`; tokens `tooltipFill`, `tooltipStroke`; tests `gallerySliderTooltipSurface`, `backdropSliderInsideOpaqueCardKeepsCardFill`, `backdropSliderRepaintDoesNotAccumulate`; pinned official comparison remains |
| `QProgressBar` | ProgressBar / ProgressRing substitute | Direct | source-audited | Determinate/indeterminate, both axes, inversion, disabled, periodic repaint and timer cleanup covered; live comparison remains |
| `QTabBar` / `QTabWidget` | TabView; South/East/West dock tabs extend the same attached surface along the pane-facing edge | Direct + consistency extension | partial — issue #88 selected dock-tab surface reopened 2026-11-21 | Token `veiledCard(t.layer)`; tests `dockTabLabelOrientation`, `tabPaneCardVeilsOverComposited`, `largeFontControlSizing`; full official parity pending |
| popup `QListView` | ComboBox item | Direct | source-audited | Selected pill, hover/down, row height, scrolling; test `comboOpenPopupKeyboardNavMovesHoverPill` |
| `QComboBox` popup interior under a granted popup backdrop (composited `Qt::Popup` container + view/viewport) | ComboBox flyout surface over Desktop Acrylic | Direct (backdrop extension of the ComboBox and popup `QListView` rows above) | fixed 2026-10-04 (transparent popup band → popup-tint refill; interior pixel-identical to NONE recipe) | Token `popupSurfaceColor`; `DropdownContentMargin` `0,4,0,4`; test `comboPopupViewportRebuildsPopupTint`; live re-review under Mica remains before any promotion |
| `QLineEdit` + `QCompleter` (PopupCompletion) | AutoSuggestBox | Semantic variant | partial — live local interaction observed, full parity pending | Helpers `paintPopupRowPill`, `popupRowPillRect`; tests `autoSuggestResolvedFramePreservesRgb`, `autoSuggestPopupHitTestAndFallback`; full official side-by-side pending |
| `QListView` / `QListWidget` | ListView | Direct | source-audited | 40 px rows, subtle hover/selected/down layers, accent selection pill, icons/checks, editing, disabled and keyboard focus; live pointer sequence remains |
| `QTreeView` / `QTreeWidget` | TreeView; multi-column header extension | Direct + consistency extension | partial — multi-column highlight reopened (#86); Compact header reopened 2026-11-19; #55 glyph fixed 2026-11-15 | Pinned `TreeViewItem.xaml` @ `9f89c2da` (`GlyphSize` 8, 10 px icon-text gap); tests `treeHeaderDensityGeometry`, `treeBranchGlyphUsesWinUIGlyphSize`, `treeIconTextGapMatchesWinUI`; WinUI TreeView has no column-header template — consistency extension, not an official Compact header; full side-by-side remains |
| `QTableView` / `QTableWidget` / headers | DataGrid-like extension | Consistency extension | partial — #85 elision reopened 2026-11-20; #83 Compact reopened 2026-11-19; previous Standard pass 2026-11-05 superseded | Pinned [Compact.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/dll/DensityStyles/Compact.xaml); tests `tableCellElidesOverflow`, `tableHeaderLabelKeepsLeadingEdgeWithSortColumn`; token `tableHeaderFill`; no core WinUI DataGrid claimed; side-by-side remains |
| `QMenu` / `QMenuBar` | MenuFlyout / menu bar extension | Direct + extension | partial - in-card edge defect and popup reopen fixed 2026-11-05; full side-by-side remains | Token `DividerStrokeColorDefaultBrush`; test `menuMicaToggleKeepsPaintedEdges`; Wayland opening motion skipped (`toplevelWindowEffectsUnsupported`); full WinUI side-by-side remains |
| `QCalendarWidget` inline + popup | CalendarView + popup extension | Consistency extension | partial — reopened 2026-09-17 (inline) and 2026-09-18 (Mica); popup stroke reopened 2026-11-14 | Pinned [CalendarView_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/CalendarView_themeresources.xaml); tokens `CalendarViewBorderBrush`, `ControlStrokeColorDefaultBrush`; test `calendarPopupBorderStroke`; native Windows comparison remains |
| `QScrollBar` | ScrollBar | Direct | Verified 2026-11-22 — #109 thumb matched to pinned 6 px stroke; maintainer native comparison confirmed | Pinned `ScrollBar_themeresources.xaml` @ `9f89c2da` in `winui-2.4/manifest.json`; tokens `ScrollBarThumbBorderBrush`, `ControlStrongFillColorDefaultBrush`, `strokeStrong`; tests `scrollBarContract`, `scrollBarHorizontalAndReentry`, `disabledBarGrooveKeepsRoleAlpha`, `scrollBarHairlineColumns` |
| `QGroupBox` | Fluent card grouping | Consistency extension | Verified 2026-11-05 - live Gallery pass over the scrolled Dialogs page under Mica | Token `veiledCard(t.layer)`; tests `groupBoxTitleHonorsAlignment`, `groupCardChildKeepsCardFillOverComposited` |
| `QSplitter` | Fluent separator | Consistency extension | partial — issue #272 brush collision fixed offscreen 2026-12-10; live Gallery side-by-side pending | Tokens `ControlStrokeColorSecondaryBrush` (rest; `ControlStrongFillColorDefaultBrush` not reused); tests `splitterUsesDividerBrush`, `splitterGripHoverOnlyOnHandle`, `toolBarGripHoverFromButton`; no official WinUI Splitter template exists — consistency extension |
| `QDockWidget` | Fluent layer/card docking | Compound behavior + consistency extension | Partial — title regression reopened 2026-11-21, issue #87; Mica-toggle evidence reopened 2026-11-20 | Pinned [Compact.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/dll/DensityStyles/Compact.xaml); tests `dockTitleButtonsStayFlatAndInset`, `dockTitleComposition`, `dockTitleOwnershipLifecycle`; title minimum is an extension, not an official docking template; full parity remains |
| `QStatusBar` / `QSizeGrip` | Window footer / resize affordance — **bare material, recipe 2 (chrome reveal)**; grip paints no glyph (issue #110, 2026-11-22) | Consistency extension | fixed for the grip glyph (Windows live check pending); live resize/high-DPI still open | Chrome-reveal recipe 2 over live material; no grip glyph painted (#110); names `PM_SizeGripSize`, `PE_PanelStatusBar`, `CE_SizeGrip`; live resize/high-DPI comparison remains |
| opted-in `QDialog` / `QMessageBox` | ContentDialog | Compound mapping | partial — footer separator reopened 2026-11-14 | Token `CardStrokeColorDefaultBrush`; tests `messageBoxContentDialogContract`, `messageBoxRichTextLabelsDoNotOverlap`; 2026-12-11 Gallery check not pixel-exact, row stays partial; live modality/dismissal comparison remains |
| `QWizard` / `QWizardPage` | Multi-step dialog composition | Consistency extension | partial — palette override reopened 2026-11-21; footer separator reopened 2026-11-14 | Tokens `SolidBackgroundFillColorBase`, `dialogCommandFillColor`, `CardStrokeColorDefaultBrush`; tests `wizardSurfaceContract`, `wizardHeaderUsesUniformSurface`, `wizardPreservesApplicationPalette`; live WinUI comparison remains |
| `QAbstractItemView[winuiNavigationView=true]` | NavigationView item | Semantic variant | partial - in-card defect fixed 2026-11-05; uniform-mica direction accepted 2026-10-06 | States `Selected`, `PointerOverSelected`, `PressedSelected`; tests `navigationSelectedStateFill`, `navigationIconlessTextInset`; shell pane and palette preview stay on bare material; Compact official instance, mouse-down frame, keyboard focus and motion remain unverified |
| `QFrame[winuiSettingsCard=true]` + child `[winuiSettingsCardExpansion=true]` / settings-card and SettingsExpander composition | Gallery Settings page | Semantic variant + compound behavior | partial — #111 corner radius fixed 2026-11-22; #56 reopened 2026-11-14; official comparison remains | Pinned `SettingsCard.xaml` @ `a2fa47ad`, `ControlCornerRadius` @ `9f89c2da`; tokens `CardBackgroundFillColorDefault`, `CardStrokeColorDefault`, `ExpanderContentBorderBrush`; tests `settingsCardCornerRadius`, `settingsCardExpansion`, `settingsCardStockExpansionAnimationLifecycle`; multiple arbitrary child rows and ItemsHeader/ItemsFooter not claimed |
| `Top-level QWidget[winuiBackdrop=mica]` (+ `micaalt`, `acrylic`) | Window SystemBackdrop (Mica / Mica Alt / Desktop Acrylic via `DWMWA_SYSTEMBACKDROP_TYPE`) | Direct | partial — client background erase reopened 2026-11-20; caption lifecycle reopened 2026-09-19 | Tests `micaToggleClearsVacatedClientPixels`, `windowBackgroundEraseIsRectangularAndClipped`, `backdropLifecycleContract`, `islandScrollPostsFullViewportRepaint`; helpers `applyBackdrop`, `clearForBackdropFill`; live first-frame and official verification incomplete, mechanism tests do not restore a verified status |
| `QTabWidget` pane + item-view card inside `winuiSurface=content` under a live backdrop | TabView content card over SystemBackdrop (same veiled LayerFill card recipe as the Fluent group card) | Direct (backdrop extension of the TabView/ListView rows above) | Verified 2026-11-05 - live Gallery pass over the Collections page under Mica (defect 2026-10-03) | Tokens `veiledCard(t.layer)`, `t.control`, `t.surface`, `VeiledCardAlpha`; tests `tabPaneCardVeilsOverComposited`, `tabPaneCardLinksStayOpaqueWhileIslandSharesMaterial`, `galleryTreeKeepsCardFillOverComposited` |
| child viewport / editor / splitter / check / lineedit inside an opaque card under a live backdrop | child control over a card surface (WinUI paints children on the card, never a hole to the material) | Consistency extension (backdrop contract of the `QGroupBox` row above) | Verified 2026-11-05 - live Gallery pass; defect 2026-10-04 fixed, mechanism green 2026-11-05 | Token `veiledCard(t.layer)`; guard `insideOpaqueCard`; tests `groupCardChildKeepsCardFillOverComposited`, `backdropSliderInsideOpaqueCardKeepsCardFill`, `scrollBarInsideOpaqueCardKeepsCardFill`, `treeSelectionKeepsCardFillOverComposited` |
| Standard-flavour button child inside an opaque `QGroupBox` card under a live backdrop (gallery `floatDockButton` in `dockGroup`) | Fluent Button over the group card: ControlFillColorDefault composites ON the card's LayerFill, never on the bare material | Consistency extension (backdrop contract of the `QGroupBox` / card-child rows above) | fixed 2026-10-04 (32 px unfilled band → card-tone rebuild; Gallery Mica re-capture clean) | Tokens `veiledCard(t.layer)`, `controlSurface`; guard `insideOpaqueCard`; test `standardButtonInsideCardKeepsCardFillOverComposited`; live re-review under Mica remains before any promotion |
| `QWidget#palettePreview` palette-lab preview card under a live backdrop (gallery `palettePreview` + `previewCheck` / `previewEdit` children) | Fluent card surface over SystemBackdrop (same veiled LayerFill card recipe as the `QGroupBox` card) | Consistency extension (backdrop contract of the `QGroupBox` / card-child rows above) | Verified 2026-11-05 - live Mica pass; defect 2026-10-04 resolved by 2026-10-06 uniform-mica direction (bare material, no veil claimed) | Tokens `cardVeil(t.layer)`, `VeiledCardAlpha`; test `palettePreviewCardKeepsCardFillOverComposited` asserts bare panel, self-painted children (`previewCheck`, `previewEdit`) and the NONE twin |
| NavigationView sample inside an opaque `QGroupBox` card under a live backdrop (gallery `standardDensityNav` / `compactDensityNav` in `densityComparisonGroup`) | NavigationView item over the group card: rest rows keep the card LayerFill, never a hole to the material | Semantic variant (backdrop contract of the NavigationView / `QGroupBox` rows above) | Verified 2026-11-05 - live Mica pass; defect 2026-10-04 fixed, mechanism green 2026-11-05 | Token `cardVeil(t.layer)` at `VeiledCardAlpha`; test `navSampleInCardKeepsCardFillOverComposited`; top-level and palette-preview navigation stay on bare material (recipe 2) |
| `QMenuBar` sample inside an opaque `QGroupBox` card under a live backdrop (gallery `standardDensityMenu` / `compactDensityMenu` in `densityComparisonGroup`) | Menu bar extension over the group card: bar keeps the card LayerFill, never a hole to the material | Direct + extension (backdrop contract of the `QMenu` / `QGroupBox` rows above) | Verified 2026-11-05 - live Mica pass; defect 2026-10-04 fixed, mechanism green 2026-11-05 | Token `cardVeil(t.layer)` at `VeiledCardAlpha`; tests `menuSampleInCardKeepsCardFillOverComposited`, `shellMenuBarRevealsMaterial`; shell bar stays recipe 2 (bare material) |
| `QRubberBand` | Selection marquee (no WinUI equivalent) | Consistency extension | Verified 2026-11-07 - live Gallery pass on the Collections page (dragged marquee); no WinUI rubber-band element | Token `QPalette::Highlight` (1 px stroke, 20% body, solid when `opaque`); tests `rubberBandUsesSelectionAccent`, `galleryRubberBandReachable`; no pinned template backs the value |
| `QKeySequenceEdit` | KeyTip-style filled keycaps over the TextBox shell (WinUI 3 has no shortcut recorder and no keycap control) | Consistency extension | source-audited + Gallery example; claimed via the `QLineEdit` TextBox contract, not a new template; live comparison remains | Pinned `MenuFlyout_themeresources.xaml` `KeyboardAcceleratorTextBlock`; tokens `KeyTipBackground`, `KeyTipForeground`, `KeyTipBorderBrush`, `KeyTipPadding`, `textOnAccentPrimary`; test `recorderInheritsTextBoxField`; recording-state live comparison remains |
| `QToolBox` | Expander (accordion of single-open expanders) | Direct | Verified 2026-11-07 - live Gallery pass on the Dialogs & states page, light and dark; pinned Expander @ `9f89c2da` (schema 2.4) | Pinned `Expander_themeresources.xaml` + `Expander.xaml` @ `9f89c2da`; tokens `ExpanderHeaderBackground`, `ExpanderHeaderPadding`, `ExpanderChevronMargin`; tests `expanderHeaderUsesPinnedGeometry`, `headersShareOneCardAcrossPages`, `headerCornerCutoutsStayOnBodySurface`, `chevronRotatesWithCurrentPage`; Qt-owned size hint/body stay shortfalls |
| `QGraphicsView` / `QGraphicsScene` viewport | ScrollViewer hosting a Canvas (layout primitives, no control template) | Not covered for scene items; consistency extension for viewport chrome only | partial — viewport-chrome evidence added 2026-12-11; scene items remain not covered | Pinned [ScrollViewer_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/ScrollViewer_themeresources.xaml); tests `viewportInsideCardKeepsCardFillOverComposited`, `bareViewportRevealsMaterialOverComposited`; no QStyle entry paints scene items — no fidelity claim |
| `QColumnView` | ListView rows with DividerStrokeColorDefault column separators | Semantic variant (QListView rows) + consistency extension (column divider) | partial — mapping declared 2026-12-11; no live column-resize pass | Row paint inherits the `QListView`/ListView row; divider token `DividerStrokeColorDefaultBrush` (pinned in `observations.md`); no WinUI cascading-columns control — extension, not an official template |
| `QMdiArea` / `QMdiSubWindow` | WinUI TitleBar metrics (32 px header, 16 px glyphs) for the subwindow header; TabView for tabbed subwindows; card surface for subwindow frames (no WinUI MDI) | Compound behavior + consistency extension | partial — header implemented 2026-12-12, checked vs Designer `-style windows11` 2026-12-13 (#275, PR #298); floating/cascade/tabification stay Qt-owned | Pinned [TabView_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/TabView/TabView_themeresources.xaml); metrics `PM_TitleBarHeight`, `PM_TitleBarButtonSize`; token `CardStrokeColorDefault`; no official-template claim, OS caption buttons remain DWM-drawn |
| `QFileDialog` | FileOpenPicker / FileSavePicker (Windows.Storage.Pickers) | Not covered for the OS picker; ContentDialog surface for Qt-owned chrome | not covered — mapping declared 2026-12-11 | WinUI delegates file choice to [system pickers](https://learn.microsoft.com/en-us/windows/apps/develop/files/using-file-folder-pickers) with no QStyle entry point; Qt dialog chrome maps via the ContentDialog row; no picker parity claimed |
| `QColorDialog` | ColorPicker | Direct (ColorPicker) + ContentDialog host | partial — mapping declared 2026-12-11; no spectrum/slider paint contract | Pinned [ColorPicker.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/ColorPicker/ColorPicker.xaml); only the host surface inherits ContentDialog; no pixel claim for the spectrum |
| `QFontDialog` | No WinUI font picker; ContentDialog + ComboBox/ListView composition | Consistency extension | not covered — mapping declared 2026-12-11 | No WinUI FontPicker; family/style/size inherit the ComboBox, ListView and TextBox rows inside a ContentDialog surface; no official template claimed |
| `QInputDialog` | ContentDialog + TextBox | Direct composition (ContentDialog + TextBox) | partial — mapping declared 2026-12-11; lifecycle states stay in the ContentDialog row | Pinned [ContentDialog_themeresources.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/9f89c2da5a5502c263d9268fee224697c47ecb6e/controls/dev/CommonStyles/ContentDialog_themeresources.xaml) and `TextBox_themeresources_perf2026.xaml`; style owns surface, focus edge and command row through existing rows |
| `QProgressDialog` | ContentDialog + ProgressBar | Direct composition (ContentDialog + existing `QProgressBar` row) | partial — mapping declared 2026-12-11 | No separate Microsoft ProgressDialog template; Qt keeps cancel/modality semantics, bar paint inherits the `QProgressBar` row and the host inherits ContentDialog |

Backdrop row reopened 2026-09-28 (Mica OFF retained old card images; repeated
cycle blackened the Controls viewport): native test
`backdropDisableRestoresOpaqueContent` now checks opaque restoration, palette
ownership, theme refresh, toggles and scrolling. Live sequence rechecked;
broader compositor coverage remains partial.

### Reopened evidence — Mica card surfaces (2026-10-03)

Reopens backdrop/`QGroupBox`/`QTabWidget` rows; tokens unchanged, card recipe
moved. (1) Tab card unveriled under Mica: now recipe 1 (`veiledCard(t.layer)`,
`keepOpaqueContainer`, gap alpha 0); `tabPaneCardVeilsOverComposited`. (2) Card
children Source-cleared the card fill: shared `insideOpaqueCard` guard
(`winui3helpers_p.h`) on the `PE_Widget`/scroll-sync erases;
`groupCardChildKeepsCardFillOverComposited`. Re-scoped, not weakened:
`tabPaneCardLinksStayOpaqueWhileIslandSharesMaterial`.

## P1 and structural closure ledger

### Reopened evidence — shell nav pane veil (2026-10-06, reversed same day)

NONE nav pane is a tonal column; under Mica it was alpha 0 with no contour. A
recipe-1 veil was reverted same day at reviewer direction: implicit NONE
backgrounds stay on bare material (recipe 2), no new tonal step vs the parent;
in-card samples keep the card veil. Evidence: shell alpha-0 and
`palettePreview` transparent-design asserts. Baselines re-approved accordingly.

### Reopened evidence — ComboBox popup outer geometry (2026-10-02)

Mappings unchanged; density popups had an excess lower band.
`comboPopupOuterGeometry` (16 cases, 3 opens): 4 px bands, complete rows,
first-show/reopen stability. Fix: inset at polish; Show-only +8 px workaround
removed (`comboPopupSurface`, PrintWindow). Local live flyouts clean; not an
official side-by-side pass — no mapping/token/status change.

### Reopened evidence — ComboBox popup row surface (2026-10-16)

Combo popups showed a lighter top/bottom band (menus unaffected): Qt's
`QComboMenuDelegate` (`SH_ComboBox_Popup`=1) pre-fills rows from Window,
stacking the `PE_PanelMenu` tint. Fix: combo rows in `drawMenuItemControl`
Source-replace with the same Window role (unclipped); menu rows keep
`clearForBackdropFill`. Evidence: `comboRowKeepsSingleFlyoutSurfaceLayer`
(`popupSurfaceColor`, `0,4,0,4`); live confirmation 2026-10-17.

### Reopened evidence — Mica palette registry traversal (2026-10-01)

Crash in `refreshOwnedPalettes` on Mica activation: synchronous `PaletteChange`
mutates the owner registry during traversal.
`ownedPaletteRefreshSurvivesOwnerRegistration` RED→GREEN with a `QPointer`
snapshot. Mapping unchanged; repeat live activation/disable/theme sequence
before any verified claim. Limited local evidence, not a promotion.

### Reopened evidence — NavigationView palette lifecycle (2026-09-20)

Live repro: Light→Mica→Dark→Mica-off left light nav background/dark text.
`navigationBackdropThemeRestore` reproduced stale Text role and lost
inheritance/alpha. Fix: delegate temporary palettes to their state owner; main-
window refresh preserves backdrop alpha. Live replay restored dark nav with
readable text. No promotion.

### Reopened evidence — AutoSuggestBox resolved row frame (2026-09-19)

`autoSuggestResolvedFramePreservesRgb` (12 cases) showed a second tint lift on
row edges; both paint paths now use `withAlpha(Base, 255)` — no
`popupSurfaceColor` lift, token or geometry change. Native PrintWindow tests
(`autoSuggestCompositedHoverRebuildsRowFrame`) pass after, fail before; live
replay passed both themes. Renderer contract, not a material-grant proof; no
promotion.

### Reopened evidence — native caption after backdrop disable (2026-09-19)

Caption lifecycle evidence partial: Dark→Mica on→off→Light left a dark caption
over light content. `captionThemeAfterBackdropDisable` (4 sequences, immersive-
dark + PrintWindow pixels vs Window palette). Fix: disabled-backdrop captions
resolve from the current theme. Replay restores the light caption; no
promotion.

The following items are required regression contracts, independently of the
per-control live-verification status above:

| Audit item | Implementation evidence | Regression evidence |
|---|---|---|
| Read-only TextBox actions | Only Qt's private clear affordance is suppressed; action-backed buttons are untouched | `readOnlyActionRestoration` |
| Indeterminate progress repaint | Style-owned 16 ms timer runs only for `minimum == maximum`, stops for determinate and is deleted by `unpolish()` | `progressAnimationAndOrientations` |
| Animation preference gate (#52) | `Style::animationsAllowed()` = `WINUI3STYLE_DISABLE_ANIMATIONS` opt-out OR `SPI_GETCLIENTAREAANIMATION`; env wins; watcher/watchdog refreshed | `animationsAllowedFollowsSystemPreferenceAndOverride`, `animationPreferenceFollowsWindowsSetting`, `visibleProgressTracksMotionPreference` |
| Non-left slider input | Style press state, tooltip and absolute-set policy are left-button-only | `rtlGeometryAndHitTesting`, `sliderDragInteraction` |
| Extreme slider ranges | Tick arithmetic is `qint64`, capped to about 100 intervals, overflow-safe terminal condition | `sliderExtremeRangeTicks` |
| AnimatedStack effects/lifecycle | Application effects are never replaced; snapshot/effect cleanup survives reversal, removal and hide/reopen | `animatedStackEffectsAndInterruption` |
| Polish symmetry | Palettes, attributes, margins/spacing, delegate/tracking, timers, role properties restored on unpolish; explicit app font survives, style-owned default restores pre-style font | `styleMutationRestoration`, `applicationFontOverrideSurvivesUnpolish` |
| Accent role separation | Selection uses `SystemAccentColor`; control AccentFill uses the theme ramp role; text-on-accent has separate theme roles | `palettes`, `runtimeAppearanceAndDialogLifecycle` |
| Palette-owned glyphs | Fluent glyphs are explicit foreground masks; arbitrary application icons retain their colors | `buttonToolButtonAndIconContracts` |
| Icon-font fallback (#22) | Segoe present: keep private-use glyphs; absent: vector paths for simple marks, system Unicode for complex symbols; menu chevrons share the policy; partial pending Linux and per-glyph references | `simpleMarksUseVectorFallback`, `complexSymbolsUseUnicodeFallback`, `iconFallbackResolution` |
| Covered-style fallbacks | Debug assertions reject covered primitives/controls/complex controls reaching `QCommonStyle`; covered content sizing is explicit | All render/state tests plus the deterministic snapshot matrix |
| RTL and hit testing | ComboBox, menus, GroupBox, ToolButton, Slider, tabs and headers use visual geometry and direct hit testing | `rtlGeometryAndHitTesting`, `buttonToolButtonAndIconContracts` |
| Check/radio reverse motion | Check path and radio dot consume the animated progress in both directions; PressedCheck brush changes in the pinned template are discrete keyframes, not fades; rapid second clicks (`MouseButtonDblClick`) restart the press transition | `checkboxAndRadioUncheckMotion`, `radioPressShrinkUsesNormalDuration`, `radioFastClickInterruptsPressAnimation`, `radioDoubleClickPressesAgain`, `radioStateColorsAreDiscrete` |
| Navigation model lifecycle | Delegate reconnects to replacement model and selection model and resynchronizes on scroll | `navigationModelReconnectAndScroll` |
| Dialog lifecycle | Reopened 2026-11-14: style replacement defers disposal of Wizard/ContentDialog footer surfaces until Qt completes its `allWidgets` snapshot; opacity-only show motion; hide/reopen clears animation state | `runtimeAppearanceAndDialogLifecycle`, `contentDialogContract`, `applicationStyleReplacementQueuesDialogFooterDeletion` |
| Runtime theme/accent | System mode follows the platform scheme, not the style-owned palette; watcher refreshes owned palettes/windows/popups; explicit app palette retained through theme/unpolish | `runtimeAppearanceAndDialogLifecycle`, `applicationPaletteOverrideSurvivesThemeAndUnpolish`, `systemModeFollowsPlatformSchemeOverStyleOwnedPalette`, `comboPopupContract` |
| Wrapped application style palette | `QProxyStyle` `polish(QPalette &)` hook routes the standard palette on install/refresh so a wrapper `Highlight` tint reaches `Tokens::selectionAccent` | `proxyStylePolishTintReachesApplicationPalette`, `proxyStylePolishTintReachesSelectionMarker`, `proxyStylePolishTintSurvivesThemeAndAccentRefresh` |
| Popup first frame | ComboBox selection/scroll are prepared before presentation; MenuFlyout insets are installed before first size negotiation | `comboPopupContract`, `menuSizingContract`, `comboPopupSurface` |

`partial`/`not covered` rows are not fidelity claims; close their missing
states or narrow the public claims. CI repair 2026-10-26: mappings consume
`PE_Widget` when no material paint applies
(`navigationSingleSnapshotRestoreOrder`, `micacard_unit`,
`galleryThemeSwitchWhileGrantedThenDisable`); uninstalled-style setters stay
inert (`uninstalledStyleDoesNotRefreshApplication`). No promotion.

## Coverage backlog

Follow-up candidates, not coverage claims; remove once mapped above; never
promote from a green test alone.

- Rows track their own status, not here: `QScrollBar` Verified 2026-11-22;
  `QSplitter`/`QDialog` live-checked vs Gallery 3.0.4.0 on 2026-12-11 (no plain
  ScrollBar page — `AnnotatedScrollBar` only; no WinUI Splitter). Row states
  stay partial; no promotion from that check alone.
- Families mapped 2026-12-11 before implementation: `QGraphicsView`,
  `QColumnView`, `QMdiArea`/`QMdiSubWindow`, composed
  `QFileDialog`/`QColorDialog`/`QFontDialog`/`QInputDialog`/`QProgressDialog` —
  a mapping is not an implementation claim (§1). `QFontComboBox`/`QUndoView`
  inherit `QComboBox`/`QListView` paint (subclass audit above).

Qt tab labels keep mnemonic semantics on TabView (#222): `&Reports` shows
“Reports”, `&&` a literal ampersand.

## Backdrop polish request ordering (2026-12-19)

The existing Mica mapping is unchanged. A Gallery-hosted native window whose
backdrop changed from Mica to none before queued polish work ran restored the
stale Mica request. `queuedPolishBackdropRespectsLatestRequest` covers the
ordering; compositor and official Gallery comparison remain pending.
