// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/render.h"
#include <cairo.h>
#include <cairo-ft.h>
#include <cairo-pdf.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>

namespace turjan {
namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
using Surface = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>;
using Context = std::unique_ptr<cairo_t, decltype(&cairo_destroy)>;
using Face = std::unique_ptr<cairo_font_face_t, decltype(&cairo_font_face_destroy)>;
struct Backing {
    FontFace font;
    FT_Library library = nullptr;
    FT_Face face = nullptr;
    explicit Backing(const FontFace& input) : font(input) {}
    ~Backing() {
        if (face) FT_Done_Face(face);
        if (library) FT_Done_FreeType(library);
    }
};
cairo_user_data_key_t key;

// Cairo may retain scaled-font caches after this local renderer dies. Attach the
// exact layout font bytes/FT state to Cairo's actual last face reference.
Face cairo_face(const FontFace& font) {
    auto backing = std::make_unique<Backing>(font);
    require(FT_Init_FreeType(&backing->library) == 0, "FT initialization failed");
    require(font.bytes().size() <= static_cast<std::size_t>(std::numeric_limits<FT_Long>::max()), "Font is too large for FT");
    require(FT_New_Memory_Face(backing->library, font.bytes().data(), static_cast<FT_Long>(font.bytes().size()),
                             font.index(), &backing->face) == 0, "FT cannot open exact layout face");
    if (!font.variations().empty()) {
        FT_MM_Var* raw = nullptr;
        require(FT_Get_MM_Var(backing->face, &raw) == 0, "FT cannot read font variation axes");
        auto release = [library = backing->library](FT_MM_Var* value) { FT_Done_MM_Var(library, value); };
        std::unique_ptr<FT_MM_Var, decltype(release)> axes(raw, release);
        std::vector<FT_Fixed> coordinates(raw->num_axis);
        for (FT_UInt i = 0; i < raw->num_axis; ++i) {
            coordinates[i] = raw->axis[i].def;
            for (const auto& axis : font.variations()) if (axis.tag == raw->axis[i].tag) coordinates[i] = static_cast<FT_Fixed>(std::llround(axis.value * 65536.));
        }
        const auto count = raw->num_axis;
        require(FT_Set_Var_Design_Coordinates(backing->face, count, coordinates.data()) == 0, "FT cannot apply font variation coordinates");
    }
    Face face(cairo_ft_font_face_create_for_ft_face(backing->face, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP), cairo_font_face_destroy);
    require(cairo_font_face_status(face.get()) == CAIRO_STATUS_SUCCESS, "Cairo face failed");
    const auto synthesis = font.synthesis();
    const unsigned flags = synthesis.bold ? CAIRO_FT_SYNTHESIZE_BOLD : 0;
    if (flags) cairo_ft_font_face_set_synthesize(face.get(), flags);
    require(cairo_font_face_set_user_data(face.get(), &key, backing.get(),
        [](void* data) { delete static_cast<Backing*>(data); }) == CAIRO_STATUS_SUCCESS, "Cannot retain Cairo font input");
    backing.release();
    return face;
}
struct Entry { FontFace input; Face face; };

// Share exact face selection between ink measurement and both output backends.
cairo_font_face_t* cached_face(std::vector<Entry>& fonts, const FontFace& input) {
    auto found = std::find_if(fonts.begin(), fonts.end(), [&](const auto& entry) {
        return entry.input.bytes().data() == input.bytes().data() && entry.input.index() == input.index();
    });
    if (found == fonts.end()) {
        fonts.push_back({input, cairo_face(input)});
        found = std::prev(fonts.end());
    }
    return found->face.get();
}

// Canonical twips become Cairo points; HB's y-up offsets become page y-down.
std::vector<cairo_glyph_t> placed_glyphs(const PlacedRun& placed, double baseline) {
    std::vector<cairo_glyph_t> glyphs;
    double x = placed.x / 20., y = (baseline+placed.baseline_shift) / 20.;
    for (const auto& glyph : placed.shaped.glyphs) {
        glyphs.push_back({glyph.id, x + glyph.offset_x / 20., y - glyph.offset_y / 20.});
        x += glyph.advance_x / 20.;
        y -= glyph.advance_y / 20.;
    }
    return glyphs;
}

// Disable device-dependent metrics for both bounds and painting.
void font_options(cairo_t* cr) {
    auto* options = cairo_font_options_create();
    cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
    cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_NONE);
    cairo_set_font_options(cr, options);
    cairo_font_options_destroy(options);
}

// Express oblique as an explicit font matrix on both backends. Cairo's FT
// oblique outline fallback reverses the slant in generated PDF subsets.
void font_matrix(cairo_t* cr, const ShapedRun& run) {
    const auto points = run.size / 20.;
    const auto shear = run.face.synthesis().italic ? -points * (0x0366A / 65536.) : 0.;
    cairo_matrix_t matrix;
    cairo_matrix_init(&matrix, points, 0, shear, points, 0, 0);
    cairo_set_font_matrix(cr, &matrix);
}

// Decoration geometry is shared by paint and invalidation/ink measurement.
// Font metrics and shifts are canonical twips, independent of screen/PDF scale.
double run_width(const PlacedRun& placed) {
    double width = 0; for (const auto& glyph : placed.shaped.glyphs) width += glyph.advance_x;
    return width;
}
std::vector<InkRectangle> decorations(const PlacedRun& placed,double baseline) {
    std::vector<InkRectangle> result;
    const auto width = run_width(placed);
    auto add = [&](TextLine line,double position,double thickness) {
        if (line == TextLine::none || width <= 0) return;
        const auto top = baseline+placed.baseline_shift-position-thickness/2;
        if (line == TextLine::double_line) {
            result.push_back({placed.x,top-thickness,width,thickness});
            result.push_back({placed.x,top+thickness,width,thickness});
        } else result.push_back({placed.x,top,width,thickness});
    };
    add(placed.style.underline,placed.shaped.underline_position,placed.shaped.underline_thickness);
    add(placed.style.strike,placed.shaped.strike_position,placed.shaped.strike_thickness);
    return result;
}
void source(cairo_t* cr,std::uint32_t color) {
    cairo_set_source_rgb(cr,((color>>16)&255)/255.,((color>>8)&255)/255.,(color&255)/255.);
}
void rectangle(cairo_t* cr,const InkRectangle& box) {
    cairo_rectangle(cr,box.x/20.,box.y/20.,box.width/20.,box.height/20.);
}

// Consume the canonical line/page glyph list directly. This bridge performs no
// shaping, font substitution, line wrapping or pagination on either backend.
void paint(cairo_t* cr, const LayoutPage& page, std::vector<Entry>& fonts, const RasterPalette& palette = {}) {
    cairo_set_source_rgb(cr, palette.paper[0], palette.paper[1], palette.paper[2]);
    cairo_paint(cr);
    cairo_set_source_rgb(cr, palette.ink[0], palette.ink[1], palette.ink[2]);
    font_options(cr);
    for (const auto& line : page.lines) {
        cairo_save(cr);
        if (line.story != body_story) {
            const auto cell = std::find_if(page.cells.begin(), page.cells.end(), [&](const auto& box) { return box.story == line.story; });
            if (cell == page.cells.end()) throw std::invalid_argument("Cell line has no canonical cell geometry");
            cairo_rectangle(cr, cell->left / 20., cell->top / 20., cell->width / 20., cell->height / 20.);
            cairo_clip(cr);
        }
        // Fill every highlighted run before ink to preserve neighboring overhangs.
        if (!palette.override_text_paint) for (const auto& placed : line.runs) {
            if (placed.style.highlight == automatic_color) continue;
            source(cr,placed.style.highlight);
            rectangle(cr,{placed.x,line.top,run_width(placed),line.height}); cairo_fill(cr);
        }
        for (const auto& placed : line.runs) {
            if (!palette.override_text_paint && placed.style.color != automatic_color) source(cr,placed.style.color);
            else cairo_set_source_rgb(cr,palette.ink[0],palette.ink[1],palette.ink[2]);
            const auto& run = placed.shaped;
            cairo_set_font_face(cr, cached_face(fonts, run.face));
            font_matrix(cr, run);
            const auto glyphs = placed_glyphs(placed, line.baseline);
            struct Group { std::size_t byte; int count; };
            std::vector<Group> groups;
            for (const auto& glyph : run.glyphs) {
                if (!groups.empty() && groups.back().byte == glyph.cluster) ++groups.back().count;
                else groups.push_back({glyph.cluster, 1});
            }
            const bool rtl = run.properties.direction == RunDirection::right_to_left;
            if (rtl) std::reverse(groups.begin(), groups.end());
            std::vector<cairo_text_cluster_t> clusters;
            for (std::size_t i = 0; i < groups.size(); ++i) {
                const auto end = i + 1 < groups.size() ? groups[i + 1].byte : run.text.size();
                clusters.push_back({static_cast<int>(end - groups[i].byte), groups[i].count});
            }
            cairo_show_text_glyphs(cr, run.text.data(), static_cast<int>(run.text.size()), glyphs.data(), static_cast<int>(glyphs.size()),
                clusters.data(), static_cast<int>(clusters.size()), rtl ? CAIRO_TEXT_CLUSTER_FLAG_BACKWARD : cairo_text_cluster_flags_t(0));
            for (const auto& box : decorations(placed,line.baseline)) rectangle(cr,box);
            cairo_fill(cr);
        }
        cairo_restore(cr);
    }
    // Borders use the same canonical physical rectangles on screen and PDF.
    // One stroke operation prevents shared edges from accumulating antialias alpha.
    cairo_new_path(cr);
    for (const auto& cell : page.cells) {
        cairo_rectangle(cr, cell.left / 20., cell.top / 20., cell.width / 20., cell.height / 20.);
    }
    if (!page.cells.empty()) { cairo_set_line_width(cr, page.cells.front().border / 20.); cairo_stroke(cr); }
    require(cairo_status(cr) == CAIRO_STATUS_SUCCESS, "Cairo glyph painting failed");
}

} // namespace
struct PageRenderer::Data { std::vector<Entry> fonts; };
PageRenderer::PageRenderer() : data_(std::make_unique<Data>()) {}
PageRenderer::~PageRenderer() = default;

// Measure actual outlines rather than trusting line height or declared font ascent:
// accents and italic overhangs can paint outside either nominal box.
std::optional<InkRectangle> PageRenderer::ink_bounds(const LineBox& line) {
    Surface surface(cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, nullptr), cairo_surface_destroy);
    require(cairo_surface_status(surface.get()) == CAIRO_STATUS_SUCCESS, "Cannot measure glyph ink");
    Context cr(cairo_create(surface.get()), cairo_destroy);
    font_options(cr.get());
    std::optional<InkRectangle> bounds;
    auto include = [&](const InkRectangle& box) {
        if (box.width <= 0 || box.height <= 0) return;
        if (!bounds) { bounds = box; return; }
        const auto right = std::max(bounds->x+bounds->width,box.x+box.width);
        const auto bottom = std::max(bounds->y+bounds->height,box.y+box.height);
        bounds->x = std::min(bounds->x,box.x); bounds->y = std::min(bounds->y,box.y);
        bounds->width = right-bounds->x; bounds->height = bottom-bounds->y;
    };
    for (const auto& placed : line.runs) {
        if (placed.style.highlight != automatic_color) include({placed.x,line.top,run_width(placed),line.height});
        for (const auto& box : decorations(placed,line.baseline)) include(box);
        const auto glyphs = placed_glyphs(placed,line.baseline);
        if (glyphs.empty()) continue;
        cairo_set_font_face(cr.get(),cached_face(data_->fonts,placed.shaped.face));
        font_matrix(cr.get(),placed.shaped);
        cairo_text_extents_t extents{};
        cairo_glyph_extents(cr.get(),glyphs.data(),static_cast<int>(glyphs.size()),&extents);
        require(cairo_status(cr.get()) == CAIRO_STATUS_SUCCESS,"Cannot measure glyph ink");
        include({(glyphs.front().x+extents.x_bearing)*20,(glyphs.front().y+extents.y_bearing)*20,extents.width*20,extents.height*20});
    }
    return bounds;
}

// Raster regions bound memory independently of page size, zoom and document length.
RasterImage PageRenderer::rasterize(const LayoutResult& layout, std::size_t page,
                                   double x, double y, int width, int height, double scale) {
    return rasterize(layout, page, x, y, width, height, scale, {});
}

// An explicit display palette changes only paint colors, not shaping/geometry.
RasterImage PageRenderer::rasterize(const LayoutResult& layout, std::size_t page,
                                   double x, double y, int width, int height, double scale,
                                   const RasterPalette& palette) {
    for (const auto& color : {palette.paper, palette.ink})
        for (const auto component : color)
            if (!std::isfinite(component) || component < 0 || component > 1)
                throw std::invalid_argument("Invalid raster palette");
    if (!layout.document || page >= layout.pages.size() || !std::isfinite(x) || !std::isfinite(y) ||
        !std::isfinite(scale) || scale <= 0 || scale > 16 || width <= 0 || height <= 0 ||
        width > 16384 || height > 16384 || std::uint64_t(width) * height > 16 * 1024 * 1024)
        throw std::invalid_argument("Invalid raster region/scale");
    Surface surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height), cairo_surface_destroy);
    require(cairo_surface_status(surface.get()) == CAIRO_STATUS_SUCCESS, "Cannot allocate raster region");
    Context cr(cairo_create(surface.get()), cairo_destroy);
    cairo_scale(cr.get(), scale * 20, scale * 20);
    cairo_translate(cr.get(), -x / 20, -y / 20);
    paint(cr.get(), layout.pages[page], data_->fonts, palette);
    cairo_surface_flush(surface.get());
    RasterImage result{width, height, std::vector<unsigned char>(std::size_t(width) * height * 3)};
    const auto* input = cairo_image_surface_get_data(surface.get());
    const auto stride = cairo_image_surface_get_stride(surface.get());
    for (int row = 0; row < height; ++row) {
        const auto* pixels = reinterpret_cast<const std::uint32_t*>(input + row * stride);
        for (int col = 0; col < width; ++col) {
            auto* output = result.rgb.data() + (std::size_t(row) * width + col) * 3;
            output[0] = static_cast<unsigned char>((pixels[col] >> 16) & 255);
            output[1] = static_cast<unsigned char>((pixels[col] >> 8) & 255);
            output[2] = static_cast<unsigned char>(pixels[col] & 255);
        }
    }
    return result;
}

// Stream through std::filesystem so Windows Unicode destinations avoid ANSI APIs.
// The renderer owns no save policy: callers must arrange atomic replacement.
void PageRenderer::write_pdf(const LayoutResult& layout, const std::filesystem::path& path) {
    if (!layout.document || layout.pages.empty()) throw std::invalid_argument("PDF requires a layout");
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open PDF destination");
    auto write = [](void* context, const unsigned char* bytes, unsigned int count) -> cairo_status_t {
        auto& stream = *static_cast<std::ofstream*>(context);
        stream.write(reinterpret_cast<const char*>(bytes), count);
        return stream ? CAIRO_STATUS_SUCCESS : CAIRO_STATUS_WRITE_ERROR;
    };
    const auto& setup = layout.document->page;
    Surface pdf(cairo_pdf_surface_create_for_stream(write, &file, setup.width / 20., setup.height / 20.), cairo_surface_destroy);
    Context cr(cairo_create(pdf.get()), cairo_destroy);
    for (const auto& page : layout.pages) {
        paint(cr.get(), page, data_->fonts);
        cairo_show_page(cr.get());
    }
    cairo_surface_finish(pdf.get());
    require(cairo_surface_status(pdf.get()) == CAIRO_STATUS_SUCCESS, "PDF finish/write failed");
    file.flush();
    require(bool(file), "PDF flush failed");
}
} // namespace turjan
