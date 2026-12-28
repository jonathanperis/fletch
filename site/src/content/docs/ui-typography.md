---
title: Studio UI & Typography
description: Zero-global immediate-mode UiContext, Studio editor widgets, modals, gamepad focus rings, and pure-Blood TrueType, TTC, CFF1/OTF, SDF, OpenType GSUB/GPOS, and bidi typography.
section: Rendering & UI
order: 6
---

Fletch ships a complete immediate-mode widget kit in **`pkg/fletch_ui`** paired with pure-Blood vector typography in **`pkg/fletch_2d`** — zero ambient globals, zero external C font engines (`FreeType`/`HarfBuzz` not required).

## Immediate-Mode `UiContext` (`fletch_ui`)

Create a `UiContext` once in your app state, bind a font mode (`Bitmap`, `Ttf`, `Sdf`, or `SdfGpu`), pick a theme (`UiStyle.dark()`, `.light()`, or `.cyber()`), and draw widgets every frame:

```blood
let ui = fletch_ui.UiContext.new(fletch_ui.UiStyle.dark())
ui.set_font_ttf(ui_font)

// Inside your frame loop (needs { fletch_2d.Draw, fletch_core.Input }):
ui.begin_frame(dt)
let split = fletch_ui.ui_split_pane(
    mut ui, 10u32, viewport, .Vertical, inspector_ratio, 0.15f32, 0.45f32, 4
)
if fletch_ui.ui_button(mut ui, 20u32, btn_rect, "Export Scene") {
    show_export = true
}
if show_export {
    fletch_ui.ui_begin_modal(mut ui, modal_rect, "Export Options", viewport)
    // ... modal controls ...
    fletch_ui.ui_end_modal(mut ui)
}
fletch_ui.ui_draw_pending_tooltip(mut ui)
ui.end_frame()
```

### Core & Studio Widgets

| Group | Available Widgets |
|---|---|
| Layout & Navigation | `ui_panel`, `ui_begin_scroll` / `ui_end_scroll`, `ui_split_pane`, `ui_tabs`, `ui_outline_row`, `ui_begin_modal` / `ui_end_modal` (focus trap) |
| Controls | `ui_label`, `ui_button`, `ui_checkbox`, `ui_slider_f32`, `ui_stepper_i32`, `ui_progress_bar`, `ui_dropdown` / `ui_dropdown_ex` |
| Data & Editing | `ui_textbox`, `ui_multiline_textbox` / `ui_multiline_textbox_clipboard` (`Ctrl/Cmd+C/X/V/A`), `ui_color_picker` / `ui_color_picker_clipboard`, `ui_virtual_list` (`ui_virtual_list_range`, **`14.8 ns`/pass** over 100k rows, `ui_compute_virtual_row_rects` `5/0` proved) |
| Overlays | `ui_context_menu_trigger` / `ui_context_menu`, `ui_tooltip` / `ui_draw_pending_tooltip` |

Full UTF-8 text entry and Gamepad D-pad / Stick / `A` / `B` / `LB` / `RB` focus navigation work out of the box without any extra glue.

## Pure-Blood Typography (`fletch_2d`)

Load fonts directly from memory bytes (`[u8]`):

- **Embedded 8×8 bitmap font:** Zero-asset fallback for debug overlays and tiny Wasm builds (`draw_text`).
- **TrueType (`.ttf` / `.ttc`) & CFF1 OpenType (`.otf`):** Supports both non-CID and CID-keyed (`FDArray`/`FDSelect`) Type 2 charstrings, composite point-anchor matching, `SCALED_COMPONENT_OFFSET`, and binary-search `cmap` + kerning lookups.
- **Analytic rasterization:** Closed-form `f64` trapezoidal scanline rasterizer with reusable `GlyphRasterScratch` (`glyph_scanline_accumulate_band`, `4/0` proved).
- **Multi-page & SDF atlases:** `load_font_from_ttf(bytes, size_px)` and `load_font_sdf(bytes, size_px, spread_px)` with crisp resolution-independent `draw_text_sdf` / `draw_text_sdf_gpu`.
- **Shaping & layout:** `FontStack` glyph fallback across multiple fonts, OpenType `GSUB` ligatures & `GPOS` PairPos Format 1/2 + `ExtensionPos` (`'DFLT'` / `'latn'`) kerning, combining-mark clustering, lightweight visual bidi with RTL bracket mirroring, strict UTF-8 decoding, word wrapping, and `Left`/`Center`/`Right`/`Justify` alignment.

```blood
let atlas = fletch_2d.load_font_sdf(font_bytes, 32.0f32, 4.0f32)?
fletch_2d.draw_text_sdf(atlas, "FLETCH STUDIO", 24.0f32, 24.0f32, 22.0f32, fletch_core.RAYWHITE)
```

> Both `fletch_ui` and `fletch_2d` remain strictly `caps: []` and link cleanly inside zero-import Wasm32 builds. See [API Reference: `fletch_ui`](/fletch/api/fletch_ui/) for every widget signature and state struct.
