// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/render.h"
#include <cairo.h>
#include <cairo-ft.h>
#include <cairo-pdf.h>
#include <utf8proc.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <list>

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
    Face face(cairo_ft_font_face_create_for_ft_face(backing->face, FT_LOAD_NO_BITMAP), cairo_font_face_destroy);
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
std::optional<InkRectangle> line_ink_bounds(const LineBox&,std::vector<Entry>&);

// Reuse outline measurements only when every geometry/decoration input agrees.
// Source offsets and caret metadata cannot change the painted ink rectangle.
bool same_ink_geometry(const LineBox& a,const LineBox& b) {
    if(a.top!=b.top || a.height!=b.height || a.baseline!=b.baseline || a.rotation!=b.rotation ||
       a.clip_to_line!=b.clip_to_line || a.vertical_clip!=b.vertical_clip || a.horizontal_clip!=b.horizontal_clip ||
       a.background_band!=b.background_band || a.images!=b.images || a.rules!=b.rules || a.runs.size()!=b.runs.size()) return false;
    if(a.runs.shares_storage(b.runs)) return true;
    for(std::size_t n=0;n<a.runs.size();++n) {
        const auto& x=a.runs[n];const auto& y=b.runs[n];
        if(x.x!=y.x || x.baseline_shift!=y.baseline_shift || x.inline_scale!=y.inline_scale || x.style!=y.style ||
           x.shaped.face.bytes().data()!=y.shaped.face.bytes().data() || x.shaped.face.index()!=y.shaped.face.index() ||
           x.shaped.size!=y.shaped.size || x.shaped.text!=y.shaped.text || x.shaped.properties.scale_percent!=y.shaped.properties.scale_percent ||
           x.shaped.underline_position!=y.shaped.underline_position ||
           x.shaped.underline_thickness!=y.shaped.underline_thickness || x.shaped.strike_position!=y.shaped.strike_position ||
           x.shaped.strike_thickness!=y.shaped.strike_thickness || x.shaped.glyphs!=y.shaped.glyphs) return false;
    }
    return true;
}

// Retain only a bounded set of immutable page payloads. Holding the value also
// forces later mutable clients to detach, so cached geometry cannot go stale.
struct PageInk {
    SharedVector<LineBox> source;
    std::vector<std::optional<InkRectangle>> bounds;
    std::size_t bytes;
};
struct InkCache {
    std::list<PageInk> pages;
    std::size_t bytes=0;
    std::vector<std::optional<InkRectangle>> scratch;
    const std::vector<std::optional<InkRectangle>>& get(const SharedVector<LineBox>& lines,std::vector<Entry>& fonts) {
        for(auto at=pages.begin();at!=pages.end();++at) if(at->source.shares_storage(lines)) {
            pages.splice(pages.begin(),pages,at);return pages.front().bounds;
        }
        constexpr std::size_t limit=8*1024*1024;
        std::size_t retained=sizeof(PageInk)+lines.capacity()*sizeof(LineBox);
        scratch.clear();scratch.reserve(lines.size());
        const PageInk* prior=pages.empty() ? nullptr : &pages.front();
        for(std::size_t n=0;n<lines.size();++n) {
            const auto& line=lines[n];
            if(prior && n<prior->source.size() && same_ink_geometry(line,prior->source[n])) scratch.push_back(prior->bounds[n]);
            else scratch.push_back(line_ink_bounds(line,fonts));
            retained+=line.carets.capacity()*sizeof(CaretStop)+line.clusters.capacity()*sizeof(ClusterBox)+line.runs.capacity()*sizeof(PlacedRun)+line.images.capacity()*sizeof(InlineImage)+line.rules.capacity()*sizeof(InlineRule);
            for(const auto& run:line.runs) {
                retained+=run.shaped.text.capacity()+run.style.family.capacity()+run.shaped.properties.language.capacity()+run.shaped.properties.script.capacity()+run.shaped.glyphs.capacity()*sizeof(ShapedGlyph)+run.shaped.graphemes.capacity()*sizeof(std::size_t)+run.shaped.missing_clusters.capacity()*sizeof(std::size_t);
                for(const auto& glyph:run.shaped.glyphs) retained+=glyph.ligature_carets.capacity()*sizeof(double);
            }
            for(const auto& image:line.images) if(image.pixels) retained+=image.pixels->pixels().size();
        }
        retained+=scratch.capacity()*sizeof(scratch.front());
        if(retained>limit) return scratch;
        while(!pages.empty() && bytes+retained>limit) {bytes-=pages.back().bytes;pages.pop_back();}
        pages.push_front({lines,std::move(scratch),retained});bytes+=retained;
        return pages.front().bounds;
    }
};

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

// Device-independent advances remain authoritative. Image output may lightly
// hint outlines to physical pixels; vector PDF/bounds retain design outlines.
void font_options(cairo_t* cr,TextAntialias antialias = TextAntialias::grayscale) {
    auto* options = cairo_font_options_create();
    const bool raster = cairo_surface_get_type(cairo_get_target(cr)) == CAIRO_SURFACE_TYPE_IMAGE;
    cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
    const bool screen = raster && antialias != TextAntialias::grayscale;
    cairo_font_options_set_hint_style(options,screen ? CAIRO_HINT_STYLE_SLIGHT : CAIRO_HINT_STYLE_NONE);
    if (raster) {
        const bool gray = antialias == TextAntialias::grayscale || antialias == TextAntialias::grayscale_hinted;
        cairo_font_options_set_antialias(options,gray ? CAIRO_ANTIALIAS_GRAY : CAIRO_ANTIALIAS_SUBPIXEL);
        cairo_font_options_set_subpixel_order(options,antialias == TextAntialias::subpixel_bgr ? CAIRO_SUBPIXEL_ORDER_BGR : CAIRO_SUBPIXEL_ORDER_RGB);
    }
    cairo_set_font_options(cr, options);
    cairo_font_options_destroy(options);
}

// Express oblique as an explicit font matrix on both backends. Cairo's FT
// oblique outline fallback reverses the slant in generated PDF subsets.
void font_matrix(cairo_t* cr, const ShapedRun& run,double inline_scale=1) {
    const auto points = run.size / 20.;
    const auto horizontal=run.properties.scale_percent/100.*inline_scale;
    const auto shear = run.face.synthesis().italic ? -points * (0x0366A / 65536.)*horizontal : 0.;
    cairo_matrix_t matrix;
    cairo_matrix_init(&matrix, points*horizontal, 0, shear, points, 0, 0);
    cairo_set_font_matrix(cr, &matrix);
}

// Decoration geometry is shared by paint and invalidation/ink measurement.
// Font metrics and shifts are canonical twips, independent of screen/PDF scale.
double run_width(const PlacedRun& placed) {
    double width = 0; for (const auto& glyph : placed.shaped.glyphs) width += glyph.advance_x;
    return width;
}
struct Decoration { InkRectangle box; TextLine pattern; bool underline; };
// Decoration geometry is shared by raster/PDF painting and conservative ink bounds.
std::vector<Decoration> decorations(const PlacedRun& placed,double baseline) {
    std::vector<Decoration> result;
    const auto width = run_width(placed);
    auto add = [&](TextLine line,double position,double thickness,bool underline) {
        if (line == TextLine::none || width <= 0) return;
        const bool heavy = line == TextLine::thick || line == TextLine::dotted_heavy || line == TextLine::dashed_heavy ||
            line == TextLine::long_dash_heavy || line == TextLine::dash_dot_heavy || line == TextLine::dash_dot_dot_heavy || line == TextLine::wave_heavy;
        if (heavy) thickness *= 2;
        const auto top = baseline+placed.baseline_shift-position-thickness/2;
        if (line == TextLine::double_line) {
            result.push_back({{placed.x,top-thickness,width,thickness},line,underline});
            result.push_back({{placed.x,top+thickness,width,thickness},line,underline});
        } else if (line == TextLine::words) {
            double pen = placed.x;
            for (const auto& glyph : placed.shaped.glyphs) {
                utf8proc_int32_t scalar = 0;
                const auto& text = placed.shaped.text;
                utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(text.data()+glyph.cluster),
                    static_cast<utf8proc_ssize_t>(text.size()-glyph.cluster),&scalar);
                const auto category = utf8proc_category(scalar);
                if (category != UTF8PROC_CATEGORY_ZS && category != UTF8PROC_CATEGORY_ZL && category != UTF8PROC_CATEGORY_ZP)
                    result.push_back({{pen,top,glyph.advance_x,thickness},line,underline});
                pen += glyph.advance_x;
            }
        } else if (line == TextLine::wave || line == TextLine::wave_heavy || line == TextLine::double_wave) {
            result.push_back({{placed.x,top-thickness,width,thickness*3},line,underline});
            if (line == TextLine::double_wave) result.push_back({{placed.x,top+thickness*3,width,thickness*3},line,underline});
        } else result.push_back({{placed.x,top,width,thickness},line,underline});
    };
    add(placed.style.underline,placed.shaped.underline_position,placed.shaped.underline_thickness,true);
    add(placed.style.strike,placed.shaped.strike_position,placed.shaped.strike_thickness,false);
    return result;
}
void source(cairo_t* cr,std::uint32_t color) {
    cairo_set_source_rgb(cr,((color>>16)&255)/255.,((color>>8)&255)/255.,(color&255)/255.);
}
void rectangle(cairo_t* cr,const InkRectangle& box) {
    cairo_rectangle(cr,box.x/20.,box.y/20.,box.width/20.,box.height/20.);
}

// Native Cairo paths keep patterned underlines vector-based at every zoom/PDF DPI.
void decoration(cairo_t* cr,const Decoration& item) {
    const auto& b = item.box; const auto p = item.pattern;
    cairo_save(cr);
    const bool wave = p == TextLine::wave || p == TextLine::wave_heavy || p == TextLine::double_wave;
    const double thickness = wave ? b.height/3 : b.height;
    cairo_set_line_width(cr,thickness/20);
    if (wave) {
        const double amplitude = (b.height-thickness)/2, period = thickness*6;
        const auto steps = std::max(1,static_cast<int>(std::ceil(b.width/(thickness*.5))));
        for (int i = 0; i <= steps; ++i) {
            const double x = b.width*i/steps, y = b.y+b.height/2+amplitude*std::sin(x/period*6.283185307179586);
            if (!i) cairo_move_to(cr,b.x/20,y/20); else cairo_line_to(cr,(b.x+x)/20,y/20);
        }
        cairo_stroke(cr);
    } else {
        std::vector<double> dash;
        if (p == TextLine::dotted || p == TextLine::dotted_heavy) dash = {1,2};
        if (p == TextLine::dashed || p == TextLine::dashed_heavy) dash = {4,2};
        if (p == TextLine::long_dash || p == TextLine::long_dash_heavy) dash = {8,3};
        if (p == TextLine::dash_dot || p == TextLine::dash_dot_heavy) dash = {5,2,1,2};
        if (p == TextLine::dash_dot_dot || p == TextLine::dash_dot_dot_heavy) dash = {5,2,1,2,1,2};
        for (auto& length : dash) length *= thickness/20;
        if (dash.empty()) { rectangle(cr,b); cairo_fill(cr); }
        else {
            cairo_set_dash(cr,dash.data(),static_cast<int>(dash.size()),0);
            cairo_move_to(cr,b.x/20,(b.y+b.height/2)/20); cairo_line_to(cr,(b.x+b.width)/20,(b.y+b.height/2)/20); cairo_stroke(cr);
        }
    }
    cairo_restore(cr);
}

// Repeating Cairo recording surfaces keep hatching vector-based in PDF and
// avoid one shape per dot across a large document. Selection palettes stay clear.
void table_backgrounds(cairo_t* cr,const LayoutPage& page,const RasterPalette& palette) {
    if(palette.override_text_paint) return;
    for(const auto& cell:page.cells) {
        const auto& shading=cell.shading;
        if(shading.background==automatic_color && shading.pattern==ShadingPattern::clear) continue;
        cairo_save(cr);
        const auto bounds=visible_vertical_bounds(cell);
        cairo_rectangle(cr,cell.left/20.,bounds.top/20.,cell.width/20.,(bounds.bottom-bounds.top)/20.); cairo_clip(cr);
        if(shading.background!=automatic_color) { source(cr,shading.background); cairo_paint(cr); }
        if(shading.pattern!=ShadingPattern::clear) {
            const cairo_rectangle_t tile_box{0,0,4,4};
            Surface tile(cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA,&tile_box),cairo_surface_destroy);
            Context brush(cairo_create(tile.get()),cairo_destroy); source(brush.get(),shading.foreground==automatic_color ? 0 : shading.foreground);
            cairo_set_line_width(brush.get(),.25);
            const auto p=shading.pattern;
            if(p==ShadingPattern::percent_25 || p==ShadingPattern::percent_50 || p==ShadingPattern::percent_75) {
                cairo_rectangle(brush.get(),0,0,2,2);
                if(p!=ShadingPattern::percent_25) cairo_rectangle(brush.get(),2,2,2,2);
                if(p==ShadingPattern::percent_75) cairo_rectangle(brush.get(),0,2,2,2);
                cairo_fill(brush.get());
            } else {
                if(p==ShadingPattern::horizontal || p==ShadingPattern::cross) { cairo_move_to(brush.get(),0,2); cairo_line_to(brush.get(),4,2); }
                if(p==ShadingPattern::vertical || p==ShadingPattern::cross) { cairo_move_to(brush.get(),2,0); cairo_line_to(brush.get(),2,4); }
                if(p==ShadingPattern::diagonal_up || p==ShadingPattern::diagonal_cross) { cairo_move_to(brush.get(),0,4); cairo_line_to(brush.get(),4,0); }
                if(p==ShadingPattern::diagonal_down || p==ShadingPattern::diagonal_cross) { cairo_move_to(brush.get(),0,0); cairo_line_to(brush.get(),4,4); }
                cairo_stroke(brush.get());
            }
            auto* pattern=cairo_pattern_create_for_surface(tile.get()); cairo_pattern_set_extend(pattern,CAIRO_EXTEND_REPEAT);
            cairo_set_source(cr,pattern); cairo_paint(cr); cairo_pattern_destroy(pattern);
        }
        cairo_restore(cr);
    }
}
// Canonical shared segments eliminate double-painted opposing cell edges. Dash
// phase follows document coordinates, so adjacent unit segments remain continuous.
void table_borders(cairo_t* cr,const LayoutPage& page) {
    for(const auto& edge:page.borders) {
        cairo_save(cr);
        if(edge.vertical_clip) {
            double x1,y1,x2,y2; cairo_clip_extents(cr,&x1,&y1,&x2,&y2);
            cairo_rectangle(cr,x1,edge.vertical_clip->top/20.,x2-x1,(edge.vertical_clip->bottom-edge.vertical_clip->top)/20.); cairo_clip(cr);
        }
        source(cr,edge.style.color==automatic_color ? 0 : edge.style.color);
        const double thickness=edge.style.width/20.; cairo_set_line_width(cr,edge.style.line==BorderLine::double_line ? thickness/3 : thickness);
        if(edge.style.line==BorderLine::dotted || edge.style.line==BorderLine::dashed) {
            const double dash[]{thickness*(edge.style.line==BorderLine::dotted ? 1 : 4),thickness*2};
            cairo_set_dash(cr,dash,2,(edge.x1==edge.x2 ? edge.y1 : std::min(edge.x1,edge.x2))/20.);
        }
        auto stroke=[&](double offset) {
            const bool horizontal=edge.y1==edge.y2;
            cairo_move_to(cr,edge.x1/20.+(horizontal ? 0 : offset),edge.y1/20.+(horizontal ? offset : 0));
            cairo_line_to(cr,edge.x2/20.+(horizontal ? 0 : offset),edge.y2/20.+(horizontal ? offset : 0)); cairo_stroke(cr);
        };
        if(edge.style.line==BorderLine::double_line) { stroke(-thickness/3); stroke(thickness/3); } else stroke(0);
        cairo_restore(cr);
    }
}

struct ImageEntry {
    std::weak_ptr<const ImageData> source;
    Surface surface{nullptr,cairo_surface_destroy};
    std::vector<Surface> pdf_views;
    std::size_t pdf_uses = 0;
};
// Cairo owns premultiplied bytes; weak source keys allow old revisions to retire.
// Raster tiles and PDF reuse one conversion per live immutable image.
cairo_surface_t* image_surface(std::vector<ImageEntry>& images,const std::shared_ptr<const ImageData>& image) {
    std::erase_if(images,[](const auto& entry) {return entry.source.expired();});
    for(auto& entry:images) if(entry.source.lock()==image) return entry.surface.get();
    Surface surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32,static_cast<int>(image->width()),static_cast<int>(image->height())),cairo_surface_destroy);
    require(cairo_surface_status(surface.get())==CAIRO_STATUS_SUCCESS,"Cannot allocate image surface");
    auto* data=cairo_image_surface_get_data(surface.get());const auto stride=cairo_image_surface_get_stride(surface.get());
    const auto pixels=image->pixels();
    for(std::uint32_t y=0;y<image->height();++y) {
        auto* row=reinterpret_cast<std::uint32_t*>(data+y*stride);
        for(std::uint32_t x=0;x<image->width();++x) {
            const auto offset=(std::size_t(y)*image->width()+x)*4;const auto alpha=pixels[offset+3];
            row[x]=(std::uint32_t(alpha)<<24)|((pixels[offset]*alpha+127)/255<<16)|((pixels[offset+1]*alpha+127)/255<<8)|((pixels[offset+2]*alpha+127)/255);
        }
    }
    cairo_surface_mark_dirty(surface.get());images.push_back({image,std::move(surface)});return images.back().surface.get();
}

// Cairo 1.18.6 appends repeated PDF XObject names within a page. Distinct
// occurrence views avoid duplicate keys while sharing the converted pixel data.
cairo_surface_t* pdf_image_surface(std::vector<ImageEntry>& images,const std::shared_ptr<const ImageData>& image) {
    auto* base=image_surface(images,image);
    auto& entry=*std::find_if(images.begin(),images.end(),[&](const auto& value) {return value.surface.get()==base;});
    const auto occurrence=entry.pdf_uses++;
    if(!occurrence) return base;
    while(entry.pdf_views.size()<occurrence) {
        Surface view(cairo_image_surface_create_for_data(cairo_image_surface_get_data(base),CAIRO_FORMAT_ARGB32,
            cairo_image_surface_get_width(base),cairo_image_surface_get_height(base),cairo_image_surface_get_stride(base)),cairo_surface_destroy);
        require(cairo_surface_status(view.get())==CAIRO_STATUS_SUCCESS,"Cannot allocate shared PDF image view");
        static cairo_user_data_key_t backing_key;
        Surface backing(cairo_surface_reference(base),cairo_surface_destroy);
        require(cairo_surface_set_user_data(view.get(),&backing_key,backing.get(),[](void* source) {cairo_surface_destroy(static_cast<cairo_surface_t*>(source));})==CAIRO_STATUS_SUCCESS,"Cannot retain PDF image backing");
        backing.release();entry.pdf_views.push_back(std::move(view));
    }
    return entry.pdf_views[occurrence-1].get();
}

// Consume the canonical line/page glyph list directly. This bridge performs no
// shaping, font substitution, line wrapping or pagination on either backend.
void paint(cairo_t* cr, const LayoutPage& page, const DocumentState& state, std::vector<Entry>& fonts,std::vector<ImageEntry>& images, const RasterPalette& palette = {}, TextAntialias antialias = TextAntialias::grayscale,const std::vector<std::optional<InkRectangle>>* ink=nullptr) {
    std::erase_if(images,[](const auto& entry) {return entry.source.expired();});
    const bool pdf=cairo_surface_get_type(cairo_get_target(cr))==CAIRO_SURFACE_TYPE_PDF;
    if(pdf) for(auto& image:images) image.pdf_uses=0;
    cairo_set_source_rgb(cr, palette.paper[0], palette.paper[1], palette.paper[2]);
    cairo_paint(cr);
    cairo_set_source_rgb(cr, palette.ink[0], palette.ink[1], palette.ink[2]);
    font_options(cr,antialias);
    table_backgrounds(cr,page,palette);
    for(const auto& frame:page.frames) {
        cairo_save(cr);cairo_rectangle(cr,frame.left/20.,frame.top/20.,frame.width/20.,frame.height/20.);
        if(frame.background!=automatic_color) {source(cr,frame.background);cairo_fill_preserve(cr);}
        if(frame.border.line!=BorderLine::none) {source(cr,frame.border.color);cairo_set_line_width(cr,frame.border.width/20.);cairo_stroke(cr);}
        cairo_new_path(cr);cairo_restore(cr);
    }
    double clip_left=0,clip_top=0,clip_right=0,clip_bottom=0,pad_x=2,pad_y=2;
    if(ink) {
        cairo_clip_extents(cr,&clip_left,&clip_top,&clip_right,&clip_bottom);
        cairo_device_to_user_distance(cr,&pad_x,&pad_y);
        clip_left-=std::abs(pad_x);clip_top-=std::abs(pad_y);clip_right+=std::abs(pad_x);clip_bottom+=std::abs(pad_y);
    }
    for (std::size_t n=0;n<page.lines.size();++n) {
        if(ink) {
            const auto& box=(*ink)[n];
            if(!box || box->x/20.>=clip_right || (box->x+box->width)/20.<=clip_left || box->y/20.>=clip_bottom || (box->y+box->height)/20.<=clip_top) continue;
        }
        const auto& line=page.lines[n];
        cairo_save(cr);
        if(line.vertical_clip) {
            double x1,y1,x2,y2; cairo_clip_extents(cr,&x1,&y1,&x2,&y2);
            cairo_rectangle(cr,x1,line.vertical_clip->top/20.,x2-x1,(line.vertical_clip->bottom-line.vertical_clip->top)/20.); cairo_clip(cr);
        }
        if(line.horizontal_clip) {
            double x1,y1,x2,y2;cairo_clip_extents(cr,&x1,&y1,&x2,&y2);
            cairo_rectangle(cr,line.horizontal_clip->left/20.,y1,(line.horizontal_clip->right-line.horizontal_clip->left)/20.,y2-y1);cairo_clip(cr);
        }
        if (find_story(state,line.story).kind==StoryKind::table_cell) {
            const auto cell = std::find_if(page.cells.begin(), page.cells.end(), [&](const auto& box) { return box.story == line.story; });
            if (cell == page.cells.end()) throw std::invalid_argument("Cell line has no canonical cell geometry");
            cairo_rectangle(cr, cell->left / 20., cell->top / 20., cell->width / 20., cell->height / 20.);
            cairo_clip(cr);
        }
        const auto& turn=line.rotation;
        if(turn.direction!=CellTextDirection::horizontal) {
            cairo_matrix_t transform;
            if(turn.direction==CellTextDirection::clockwise)
                cairo_matrix_init(&transform,0,1,-1,0,(turn.x+turn.y+turn.height)/20.,(turn.y-turn.x)/20.);
            else cairo_matrix_init(&transform,0,-1,1,0,(turn.x-turn.y)/20.,(turn.y+turn.width+turn.x)/20.);
            cairo_transform(cr,&transform);
        }
        if(line.clip_to_line) {
            double x1,y1,x2,y2; cairo_clip_extents(cr,&x1,&y1,&x2,&y2);
            cairo_rectangle(cr,x1,line.top/20.,x2-x1,line.height/20.); cairo_clip(cr);
        }
        if(line.background_band && !palette.override_text_paint) {
            source(cr,line.background);cairo_rectangle(cr,line.background_band->left/20.,line.top/20.,(line.background_band->right-line.background_band->left)/20.,line.height/20.);cairo_fill(cr);
        }
        for(const auto& rule:line.rules) {
            cairo_save(cr);
            if(palette.override_text_paint || rule.color==0x1000000) cairo_set_source_rgb(cr,palette.ink[0],palette.ink[1],palette.ink[2]);
            else cairo_set_source_rgb(cr,((rule.color>>16)&255)/255.,((rule.color>>8)&255)/255.,(rule.color&255)/255.);
            cairo_rectangle(cr,rule.x/20.,(line.baseline+rule.y)/20.,rule.width/20.,rule.thickness/20.);cairo_fill(cr);cairo_restore(cr);
        }
        for(const auto& image:line.images) {
            cairo_save(cr);cairo_translate(cr,image.x/20.,(line.baseline-image.height)/20.);
            if(image.rotation) {
                cairo_translate(cr,image.width/40.,image.height/40.);
                cairo_rotate(cr,image.rotation*3.14159265358979323846/10800000.);
                cairo_translate(cr,-image.width/40.,-image.height/40.);
            }
            if(!image.pixels) {
                // Offline linked image: retain physical extent visibly, never fetch a URI.
                cairo_set_source_rgb(cr,.5,.5,.5);cairo_set_line_width(cr,.5);
                cairo_rectangle(cr,.25,.25,std::max(0.,image.width/20.-.5),std::max(0.,image.height/20.-.5));cairo_stroke(cr);cairo_restore(cr);continue;
            }
            cairo_scale(cr,image.width/20./image.pixels->width(),image.height/20./image.pixels->height());
            auto* surface=pdf ? pdf_image_surface(images,image.pixels) : image_surface(images,image.pixels);
            cairo_set_source_surface(cr,surface,0,0);cairo_paint(cr);cairo_restore(cr);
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
            font_matrix(cr, run,placed.inline_scale);
            const auto glyphs = placed_glyphs(placed, line.baseline);
            if (!palette.override_text_paint && (placed.style.shadow || placed.style.emboss || placed.style.engrave)) {
                // Offset glyph paths are paint effects only; do not duplicate PDF text.
                const double offset = placed.style.size*.06/20;
                cairo_save(cr);
                cairo_translate(cr,offset,offset);
                cairo_set_source_rgba(cr,0,0,0,.4);
                if (placed.style.emboss || placed.style.engrave) {
                    const double light = placed.style.engrave ? 1. : 0.;
                    cairo_set_source_rgb(cr,light,light,light);
                }
                cairo_glyph_path(cr,glyphs.data(),static_cast<int>(glyphs.size())); cairo_fill(cr);
                if (placed.style.emboss || placed.style.engrave) {
                    cairo_translate(cr,-offset*2,-offset*2);
                    const double light = placed.style.engrave ? 0. : 1.;
                    cairo_set_source_rgb(cr,light,light,light);
                    cairo_glyph_path(cr,glyphs.data(),static_cast<int>(glyphs.size())); cairo_fill(cr);
                }
                cairo_restore(cr);
            }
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
            cairo_save(cr);
            if (placed.style.outline && !palette.override_text_paint) {
                if (placed.style.highlight != automatic_color) source(cr,placed.style.highlight);
                else cairo_set_source_rgb(cr,palette.paper[0],palette.paper[1],palette.paper[2]);
            }
            cairo_show_text_glyphs(cr, run.text.data(), static_cast<int>(run.text.size()), glyphs.data(), static_cast<int>(glyphs.size()),
                clusters.data(), static_cast<int>(clusters.size()), rtl ? CAIRO_TEXT_CLUSTER_FLAG_BACKWARD : cairo_text_cluster_flags_t(0));
            cairo_restore(cr);
            if (placed.style.outline && !palette.override_text_paint) {
                cairo_set_line_width(cr,std::max(1.,placed.style.size*.025)/20);
                cairo_glyph_path(cr,glyphs.data(),static_cast<int>(glyphs.size())); cairo_stroke(cr);
            }
            for (const auto& item : decorations(placed,line.baseline)) {
                cairo_save(cr);
                if (item.underline && !palette.override_text_paint && placed.style.underline_color != automatic_color) source(cr,placed.style.underline_color);
                decoration(cr,item); cairo_restore(cr);
            }
        }
        cairo_restore(cr);
    }
    table_borders(cr,page);
    require(cairo_status(cr) == CAIRO_STATUS_SUCCESS, "Cairo glyph painting failed");
}

std::optional<InkRectangle> line_ink_bounds(const LineBox& line,std::vector<Entry>& fonts) {
    Surface surface(cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, nullptr), cairo_surface_destroy);
    require(cairo_surface_status(surface.get()) == CAIRO_STATUS_SUCCESS, "Cannot measure glyph ink");
    Context cr(cairo_create(surface.get()), cairo_destroy);
    font_options(cr.get());
    std::optional<InkRectangle> bounds;
    auto include = [&](InkRectangle box) {
        if(line.clip_to_line) {
            const auto bottom=std::min(box.y+box.height,line.top+line.height);
            box.y=std::max(box.y,line.top); box.height=bottom-box.y;
        }
        if(box.width<=0 || box.height<=0) return;
        const auto physical=line_rectangle(line,box.x,box.y,box.width,box.height);
        box={physical.x,physical.y,physical.width,physical.height};
        if(line.vertical_clip) {
            const auto bottom=std::min(box.y+box.height,line.vertical_clip->bottom);
            box.y=std::max(box.y,line.vertical_clip->top); box.height=bottom-box.y;
        }
        if(line.horizontal_clip) {
            const auto right=std::min(box.x+box.width,line.horizontal_clip->right);
            box.x=std::max(box.x,line.horizontal_clip->left); box.width=right-box.x;
        }
        if (box.width <= 0 || box.height <= 0) return;
        if (!bounds) { bounds = box; return; }
        const auto right = std::max(bounds->x+bounds->width,box.x+box.width);
        const auto bottom = std::max(bounds->y+bounds->height,box.y+box.height);
        bounds->x = std::min(bounds->x,box.x); bounds->y = std::min(bounds->y,box.y);
        bounds->width = right-bounds->x; bounds->height = bottom-bounds->y;
    };
    if(line.background_band) include({line.background_band->left,line.top,line.background_band->right-line.background_band->left,line.height});
    for(const auto& rule:line.rules) include({rule.x,line.baseline+rule.y,rule.width,rule.thickness});
    for(const auto& image:line.images) {
        const double angle=image.rotation*3.14159265358979323846/10800000.;
        const double width=std::abs(std::cos(angle))*image.width+std::abs(std::sin(angle))*image.height;
        const double height=std::abs(std::sin(angle))*image.width+std::abs(std::cos(angle))*image.height;
        include({image.x+(image.width-width)/2,line.baseline-image.height+(image.height-height)/2,width,height});
    }
    for (const auto& placed : line.runs) {
        if (placed.style.highlight != automatic_color) include({placed.x,line.top,run_width(placed),line.height});
        for (const auto& item : decorations(placed,line.baseline)) {
            auto band = item.box;
            if (item.pattern == TextLine::wave || item.pattern == TextLine::wave_heavy || item.pattern == TextLine::double_wave) {
                const double pad = band.height/6;
                band.x -= pad; band.y -= pad; band.width += pad*2; band.height += pad*2;
            }
            include(band);
        }
        const auto glyphs = placed_glyphs(placed,line.baseline);
        if (glyphs.empty()) continue;
        cairo_set_font_face(cr.get(),cached_face(fonts,placed.shaped.face));
        font_matrix(cr.get(),placed.shaped,placed.inline_scale);
        cairo_text_extents_t extents{};
        cairo_glyph_extents(cr.get(),glyphs.data(),static_cast<int>(glyphs.size()),&extents);
        require(cairo_status(cr.get()) == CAIRO_STATUS_SUCCESS,"Cannot measure glyph ink");
        const double extra = (placed.style.shadow || placed.style.emboss || placed.style.engrave ? placed.style.size*.06 : 0) +
            (placed.style.outline ? std::max(1.,placed.style.size*.025)/2 : 0);
        include({(glyphs.front().x+extents.x_bearing)*20-extra,(glyphs.front().y+extents.y_bearing)*20-extra,
            extents.width*20+extra*2,extents.height*20+extra*2});
    }
    return bounds;
}

} // namespace
struct PageRenderer::Data { std::vector<Entry> fonts; std::vector<ImageEntry> images; InkCache ink; TextAntialias antialias = TextAntialias::grayscale; };
PageRenderer::PageRenderer() : data_(std::make_unique<Data>()) {}
PageRenderer::~PageRenderer() = default;
void PageRenderer::text_antialias(TextAntialias mode) {
    if (mode != TextAntialias::grayscale && mode != TextAntialias::subpixel_rgb &&
        mode != TextAntialias::subpixel_bgr && mode != TextAntialias::grayscale_hinted)
        throw std::invalid_argument("Unknown text antialias mode");
    data_->antialias = mode;
}
TextAntialias PageRenderer::text_antialias() const noexcept { return data_->antialias; }

// Measure actual outlines rather than trusting line height or declared font ascent:
// accents and italic overhangs can paint outside either nominal box.
std::optional<InkRectangle> PageRenderer::ink_bounds(const LineBox& line) {
    if(!data_->ink.pages.empty()) {
        const auto& prior=data_->ink.pages.front();
        for(std::size_t n=0;n<prior.source.size();++n)
            if(same_ink_geometry(line,prior.source[n])) return prior.bounds[n];
    }
    return line_ink_bounds(line,data_->fonts);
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
    Surface surface(cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height), cairo_surface_destroy);
    require(cairo_surface_status(surface.get()) == CAIRO_STATUS_SUCCESS, "Cannot allocate raster region");
    Context cr(cairo_create(surface.get()), cairo_destroy);
    cairo_scale(cr.get(), scale * 20, scale * 20);
    cairo_translate(cr.get(), -x / 20, -y / 20);
    const auto& ink=data_->ink.get(layout.pages[page].lines,data_->fonts);
    paint(cr.get(), layout.pages[page], *layout.document, data_->fonts,data_->images, palette,data_->antialias,&ink);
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
        paint(cr.get(), page, *layout.document, data_->fonts,data_->images);
        cairo_show_page(cr.get());
    }
    cairo_surface_finish(pdf.get());
    require(cairo_surface_status(pdf.get()) == CAIRO_STATUS_SUCCESS, "PDF finish/write failed");
    file.flush();
    require(bool(file), "PDF flush failed");
}
} // namespace turjan
