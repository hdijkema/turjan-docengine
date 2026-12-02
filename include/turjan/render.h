// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <filesystem>
#include <array>

namespace turjan {
struct RasterImage {
    int width;
    int height;
    std::vector<unsigned char> rgb; // Owned, packed RGB, top to bottom.
};
struct InkRectangle { double x, y, width, height; }; // Physical page twips.
enum class TextAntialias { grayscale, subpixel_rgb, subpixel_bgr, grayscale_hinted };
struct RasterPalette {
    std::array<double, 3> paper{1, 1, 1};
    std::array<double, 3> ink{0, 0, 0}; // Automatic text is black on white paper.
    bool override_text_paint = false; // Selection/monochrome previews suppress authored colors/fills.
}; // RGB components in [0, 1]; presentation only, never authored style.

// goal: Render canonical glyph positions with the exact retained font bytes.
// pre: One renderer per thread; supplied layouts remain immutable during calls.
// result: Clipped white-paper RGB images or embedded-font PDF; never reflows text.
// internals: Owns a Cairo/FreeType face cache; each Cairo face retains its font
//            bytes until Cairo releases its last internal scaled-font reference.
class PageRenderer {
public:
    PageRenderer();
    ~PageRenderer();
    PageRenderer(const PageRenderer&) = delete;
    PageRenderer& operator=(const PageRenderer&) = delete;
    // Presentation only; select LCD order only for an opaque, pixel-aligned
    // screen image on a known display. Hinted gray/LCD use light outline hinting;
    // default grayscale retains unhinted design outlines for portable export.
    // Invalid enum throws unchanged. Layout, ink geometry and PDF are unaffected.
    void text_antialias(TextAntialias mode);
    TextAntialias text_antialias() const noexcept;
    // Physical origin is in twips; pixel scale is independent of layout. Dimensions
    // must be positive, <=16384, with at most 16M pixels. Invalid input throws.
    RasterImage rasterize(const LayoutResult& layout, std::size_t page,
                          double x, double y, int width, int height, double pixels_per_twip);
    // Same geometry/limits, with explicit temporary paper/ink colors. Useful for
    // clipped selection painting; invalid/nonfinite components throw unchanged.
    // This does not change the normal raster or PDF palette.
    RasterImage rasterize(const LayoutResult& layout, std::size_t page,
                          double x, double y, int width, int height, double pixels_per_twip,
                          const RasterPalette& palette);
    // goal: Bound the actual glyph ink of a canonical line, including overhangs.
    // pre: Line comes from a valid layout; same thread as other renderer calls.
    // result: Page-coordinate twips, or null for a line without visible ink.
    // internals: Same retained Cairo faces/glyph positions as paint; no shaping.
    //            Callers add device antialias padding when rounding to pixels.
    std::optional<InkRectangle> ink_bounds(const LineBox& line);
    // Explicit destination; may leave a partial file on IO failure. Host owns
    // atomic publication/recovery policy. UTF-8 filesystem paths are supported.
    void write_pdf(const LayoutResult& layout, const std::filesystem::path& destination);
private:
    struct Data;
    std::unique_ptr<Data> data_;
};
} // namespace turjan
