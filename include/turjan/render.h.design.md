# Canonical rendering API

PageRenderer is the optional renderer component's concrete resource owner. It
accepts immutable LayoutResult geometry and exact retained FontFace inputs.
rasterize takes a page index, physical twip origin, pixel dimensions and pixels
per twip. Its owned packed RGB result can outlive the renderer. Dimensions and
allocation limits are checked before Cairo allocation; invalid requests throw.
ink_bounds accepts a canonical LineBox and returns optional physical page twips
enclosing actual glyph outlines, including accents/italic overhangs. An empty or
whitespace-only line returns null. It shares the paint face cache/positions without
reshaping; callers add pixel antialias padding after their screen transform. The
FLTK adapter uses old/new bounds for incremental tile/window invalidation.

RasterPalette provides optional temporary paper/ink RGB components in [0,1]. The
palette overload validates finite values and paints the same canonical glyphs;
the original overload and PDF retain their original colors. This allows clipped
selection presentation without modifying authored styles, inverting bitmaps or
assuming a pixel mask from grayscale. Palette values are copied during a call;
the caller owns no retained palette resource. It is not per-character color support.
write_pdf takes an explicit filesystem destination and embeds fonts/text mappings.
It may leave a partial file after IO failure; atomic saves belong to the host.

One renderer is confined to one thread. There are no GUI types in this API and no
shaping, pagination, system font lookup or document mutation. Source implementation
is render.cpp; the FLTK paged view and Typelior's independent output proof use it.
No tagged PDF, annotations, color fonts or rich-object painting is promised.

## Character appearance, SDK 0.4

RasterPalette::override_text_paint is presentation-only: selection/monochrome
previews override authored ink and suppress highlights without editing or reflow.
Normal RGB/PDF uses explicit RGB, automatic renderer ink and authored highlight.

## Screen sampling (2026-12-02)

TextAntialias adds a per-renderer gray/RGB/BGR screen sampling choice through the existing PIMPL, with no public structure-size change. Default RasterPalette automatic ink is now black. Portable grayscale retains unhinted design outlines; grayscale_hinted provides light screen hinting without LCD channels. Invalid enum throws unchanged; LCD requires opaque, aligned display use. PDF and ink geometry ignore this presentation setting.
