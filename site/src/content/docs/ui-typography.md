---
title: UI & Typography
description: Build immediate-mode game HUDs and Studio panels with fletch_ui and render crisp TrueType, CFF1/OTF, SDF, and OpenType shaped text with fletch_2d.
section: Rendering & UI
order: 6
---

Fletch provides an immediate-mode UI kit in [`pkg/fletch_ui`](/fletch/api/fletch_ui/) and pure-Blood vector typography in [`pkg/fletch_2d`](/fletch/api/fletch_2d/) — zero global state and zero external C font libraries.

## Immediate-Mode `UiContext`

Create a [`UiContext`](/fletch/api/fletch_ui/#uicontext) in your app state, choose a font mode (`Bitmap`, `Ttf`, `Sdf`, or `SdfGpu`) and style (`UiStyle.dark()`, `.light()`, or `.cyber()`), then draw widgets every frame:

```blood
let ui = fletch_ui.UiContext.new(fletch_ui.UiStyle.dark())
ui.set_font_ttf(move ui_font)

// Inside your frame loop (needs { fletch_2d.Draw, fletch_core.Input }):
ui.begin_frame()
let split = fletch_ui.ui_split_pane(
    mut ui, 10u32, viewport, .Vertical, inspector_ratio, 0.15f32, 0.45f32, 4
)
if fletch_ui.ui_button(mut ui, 20u32, btn_rect, "Export Scene") {
    show_export = true
}
if show_export {
    fletch_ui.ui_begin_modal(mut ui, modal_rect, "Export Options", viewport)
    // Modal widgets...
    fletch_ui.ui_end_modal(mut ui)
}
fletch_ui.ui_draw_pending_tooltip(mut ui, viewport)
ui.end_frame()
```

### Widget Reference

| Category | Widgets |
|---|---|
| Layout & Navigation | `ui_panel`, `ui_begin_scroll` / `ui_end_scroll`, `ui_split_pane`, `ui_tabs`, `ui_outline_row`, `ui_begin_modal` / `ui_end_modal` |
| Controls | `ui_label`, `ui_button`, `ui_checkbox`, `ui_slider_f32`, `ui_stepper_i32`, `ui_progress_bar`, `ui_dropdown` / `ui_dropdown_ex` |
| Editors & Data | `ui_textbox`, `ui_multiline_textbox` / `ui_multiline_textbox_clipboard` (`Ctrl/Cmd+C/X/V/A`), `ui_color_picker` / `ui_color_picker_clipboard`, `ui_virtual_list` / `ui_virtual_list_range` |
| Overlays | `ui_context_menu_trigger` / `ui_context_menu`, `ui_tooltip` / `ui_draw_pending_tooltip` |

UTF-8 text entry, mouse drag selection, deferred popup z-ordering, and gamepad D-pad/stick/`A`/`B`/`LB`/`RB` focus navigation work automatically.

## Typography & Text Layout

Load fonts directly from in-memory bytes (`[u8]`):

- **Embedded 8×8 bitmap font:** zero-asset fallback for debug overlays and tiny Wasm builds (`draw_text`).
- **TrueType (`.ttf` / `.ttc`) & CFF1 OpenType (`.otf`):** binary-search `cmap` and kerning, composite point anchors, CID-keyed `FDArray`/`FDSelect`, and exact analytic trapezoidal scanline rasterization (`GlyphRasterScratch`).
- **Multi-page & SDF atlases:** `load_font_from_ttf(bytes, size_px)` and `load_font_sdf(bytes, size_px, spread_px)` paired with `draw_text_sdf` and `draw_text_sdf_gpu`.
- **Shaping & layout:** `FontStack` glyph fallback across fonts, OpenType `GSUB` ligatures, `GPOS` PairPos Format 1/2 + `ExtensionPos` kerning, combining-mark clustering, lightweight visual bidi with RTL bracket mirroring, strict UTF-8 decoding, word wrapping, and `Left`/`Center`/`Right`/`Justify` alignment.

```blood
let atlas = fletch_2d.load_font_sdf(font_bytes, 32.0f32, 4.0f32)?
fletch_2d.draw_text_sdf(atlas, "FLETCH STUDIO", math.Vec2.new(24.0f32, 24.0f32), 22.0f32, fletch_core.RAYWHITE)
```

Both `fletch_ui` and `fletch_2d` remain strictly `caps: []` and compile cleanly into zero-import Wasm32 builds.
