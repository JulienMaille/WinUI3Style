// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

namespace WinUI3::Private {

inline constexpr auto dockTitleBarProperty = "_winui_dock_title_bar";
inline constexpr auto dockTitleButtonProperty = "_winui_dock_title_button";
inline constexpr auto dockTitleControllerProperty = "_winui_dock_title_controller";
inline constexpr auto roleProperty = "_winui_control_role";
inline constexpr auto hoverProperty = "_winui_hover_progress";
inline constexpr auto pressProperty = "_winui_press_progress";
inline constexpr auto buttonPressGenerationProperty = "_winui_button_press_generation";
inline constexpr auto buttonPressReleasePendingProperty = "_winui_button_press_release_pending";
inline constexpr auto focusProperty = "_winui_focus_progress";
inline constexpr auto focusVisibleProperty = "_winui_focus_visible";
inline constexpr auto checkProperty = "_winui_check_progress";
// Last painted glyph of a tri-state check box, so switching between
// PartiallyChecked and Checked restarts the reveal instead of swapping
// the dash and the accept tick at a standing progress of 1.0.
inline constexpr auto checkGlyphProperty = "_winui_check_glyph";
inline constexpr auto itemViewEditorProperty = "_winui_itemview_editor";
inline constexpr auto togglePositionProperty = "_winui_toggle_position";
inline constexpr auto toggleDraggingProperty = "_winui_toggle_dragging";
inline constexpr auto scrollBarInsideProperty = "_winui_scrollbar_inside";
inline constexpr auto scrollBarGenerationProperty = "_winui_scrollbar_generation";
inline constexpr auto sliderToolTipVisibleProperty = "_winui_slider_tooltip_visible";
inline constexpr auto sliderToolTipValueProperty = "_winui_slider_tooltip_value";
// Set while a slider tooltip surface refresh is already scheduled within the
// current frame, so a burst of pointer moves coalesces into one update instead
// of repainting the native popup for every event.
inline constexpr auto sliderToolTipSurfacePendingProperty = "_winui_slider_tooltip_surface_pending";
inline constexpr auto progressPhaseProperty = "_winui_progress_phase";
inline constexpr auto comboChevronProperty = "_winui_combo_chevron_progress";
inline constexpr auto editableComboArrowHoverProperty = "_winui_editable_combo_arrow_hover";
inline constexpr auto toolBarHandleHoverProperty = "_winui_toolbar_handle_hover";
inline constexpr auto editableComboEditorPressPendingProperty =
        "_winui_editable_combo_editor_press_pending";
inline constexpr auto toolBoxChevronProperty = "_winui_toolbox_chevron_progress";
inline constexpr auto settingsCardExpansionProgressProperty = "_winui_card_expansion_progress";
inline constexpr auto originalPaletteProperty = "_winui_original_palette";
inline constexpr auto originalPaletteExplicitProperty = "_winui_original_palette_explicit";
inline constexpr auto implicitPaletteSnapshotProperty = "_winui_implicit_palette_snapshot";
inline constexpr auto originalAutoFillProperty = "_winui_original_auto_fill";
inline constexpr auto originalHoverAttributeProperty = "_winui_original_hover_attribute";
inline constexpr auto originalMinimumSizeProperty = "_winui_original_minimum_size";
inline constexpr auto originalMaximumSizeProperty = "_winui_original_maximum_size";
inline constexpr auto originalLayoutConstraintProperty = "_winui_original_layout_size_constraint";
inline constexpr auto originalFrameShapeProperty = "_winui_original_frame_shape";
inline constexpr auto originalMarginsProperty = "_winui_original_layout_margins";
inline constexpr auto originalSpacingProperty = "_winui_original_layout_spacing";
inline constexpr auto originalRoleProperty = "_winui_original_control_role";
inline constexpr auto originalRoleWasValidProperty = "_winui_original_control_role_valid";
inline constexpr auto originalOpaquePaintProperty = "_winui_original_opaque_paint";
inline constexpr auto originalTranslucentBackgroundProperty =
        "_winui_original_translucent_background";
inline constexpr auto originalNoSystemBackgroundProperty = "_winui_original_no_system_background";
inline constexpr auto originalListSpacingProperty = "_winui_original_list_spacing";
inline constexpr auto originalSizePolicyProperty = "_winui_original_size_policy";
inline constexpr auto originalFocusPolicyProperty = "_winui_original_focus_policy";
inline constexpr auto originalCursorProperty = "_winui_original_cursor";
inline constexpr auto originalCardContentHiddenProperty = "_winui_original_card_content_hidden";
inline constexpr auto originalCardContentMaximumHeightProperty =
        "_winui_original_card_content_maximum_height";
inline constexpr auto ownedPaletteProperty = "_winui_theme_owned_palette";
inline constexpr auto completerOwnerProperty = "_winui_completer_owner";
inline constexpr auto calendarPopupBorderObjectName = "_winui_calendar_popup_border";

} // namespace WinUI3::Private
