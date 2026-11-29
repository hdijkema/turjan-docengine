// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <filesystem>

namespace turjan {
struct RasterImage {
    int width;
    int height;
    std::vector<unsigned char> rgb; // Owned, packed RGB, top to bottom.
};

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
    // Physical origin is in twips; pixel scale is independent of layout. Dimensions
    // must be positive, <=16384, with at most 16M pixels. Invalid input throws.
    RasterImage rasterize(const LayoutResult& layout, std::size_t page,
                          double x, double y, int width, int height, double pixels_per_twip);
    // Explicit destination; may leave a partial file on IO failure. Host owns
    // atomic publication/recovery policy. UTF-8 filesystem paths are supported.
    void write_pdf(const LayoutResult& layout, const std::filesystem::path& destination);
private:
    struct Data;
    std::unique_ptr<Data> data_;
};
} // namespace turjan
