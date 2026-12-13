# Designer examples: one variant widget per file

Each `.ui` file in this directory demonstrates **exactly one** stock Qt widget
carrying a WinUI3Style dynamic property. There are no promoted custom widgets
and no stylesheets: open a file in Designer, copy the widget (and its dynamic
property) into your own form, and the style paints it.

To preview a file with the style active, deploy `qwinui3style` (see the
top-level README) and launch Designer with it, for example:

```sh
designer -style winui3 examples/designer-ui/settings-card.ui
```

| File | Widget | Dynamic property |
|------|--------|------------------|
| `settings-card.ui` | `QFrame` | `winuiSettingsCard = true` |
| `settings-expander.ui` | `QFrame` + direct child | `winuiSettingsCard = true`, `winuiSettingsCardExpanded = false`, child `winuiSettingsCardExpansion = true` |
| `toggle-switch.ui` | `QCheckBox` | `winuiToggleSwitch = true` (optional `winuiOnText` / `winuiOffText`) |
| `accent-button.ui` | `QPushButton` | `winuiControlRole = accent` (`standard`, `subtle`, `navigation`, `destructive` also accepted) |
| `navigation-view.ui` | `QListWidget` | `winuiNavigationView = true` |
| `vertical-spin-box.ui` | `QSpinBox` | `winuiVerticalSpinButtons = true` |
| `content-dialog.ui` | `QDialog` | `winuiContentDialog = true` |
| `backdrop.ui` | top-level `QWidget` | `winuiBackdrop = mica` (`none`, `mica-alt`, `acrylic` on Windows) |
| `compact-density.ui` | container `QWidget` | `winuiDensity = compact` (inherited by children) |

Notes:

- In Designer's Property Editor, click **+** to add a dynamic property, then
  enter the name and value exactly as shown. Designer writes them into the
  `.ui` with `stdset="0"`.
- `winuiBackdrop` and `winuiDensity` are window/container properties rather
  than widget variants; the other files are the widget examples. The
  `winuiSurface` (`content` / `layer`) property is set on client widgets over
  a live backdrop; see the Gallery pages for that composition.
- The expandable card's collapsible child must be a **direct child** of the
  card frame; the style owns the chevron, hit area, focus and animation
  (`WinUI3::Style::SettingsCardProperty` and friends in
  `src/include/winui3style/winui3style.h`).
- `winui3style_examples_unit` loads every file here with `QUiLoader` and
  asserts each variant property survived, so the examples cannot silently rot.
