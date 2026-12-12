// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/shaping.h"
#include <hb.h>
#include <hb-ot.h>
#include <utf8proc.h>
#include <algorithm>
#include <limits>
#include <cmath>

namespace turjan {
namespace detail {
struct FontFaceData {
    std::vector<std::uint8_t> bytes;
    std::vector<FontVariation> variations;
    FontSynthesis synthesis;
    std::unique_ptr<hb_blob_t, decltype(&hb_blob_destroy)> blob{nullptr, hb_blob_destroy};
    std::unique_ptr<hb_face_t, decltype(&hb_face_destroy)> face{nullptr, hb_face_destroy};
    std::unique_ptr<hb_font_t, decltype(&hb_font_destroy)> font{nullptr, hb_font_destroy};
    std::uint32_t index;
    std::uint32_t upem;
};
}
struct ShapingAccess {
    static const detail::FontFaceData& data(const FontFace& face) { return *face.data_; }
};

// Copy before creating borrowed native objects; destruction order closes HB
// face/blob before bytes. Only immutable shared data crosses the worker boundary.
FontFace::FontFace(std::span<const std::uint8_t> bytes, std::uint32_t index) : FontFace(bytes, index, {}) {}

// Immutable design coordinates travel with the exact bytes/collection index.
FontFace::FontFace(std::span<const std::uint8_t> bytes, std::uint32_t index, std::span<const FontVariation> variations)
    : FontFace(bytes, index, variations, {}) {}

// Fallback effects remain attached to exact font input, never only to a GUI paint.
FontFace::FontFace(std::span<const std::uint8_t> bytes, std::uint32_t index,
                   std::span<const FontVariation> variations, FontSynthesis synthesis) {
    if (bytes.empty() || bytes.size() > std::numeric_limits<unsigned>::max())
        throw std::invalid_argument("Empty or oversized font bytes");
    auto data = std::make_shared<detail::FontFaceData>();
    data->synthesis = synthesis;
    data->bytes.assign(bytes.begin(), bytes.end());
    data->blob.reset(hb_blob_create(reinterpret_cast<const char*>(data->bytes.data()),
        static_cast<unsigned>(data->bytes.size()), HB_MEMORY_MODE_READONLY, nullptr, nullptr));
    if (hb_blob_get_length(data->blob.get()) != bytes.size()) throw std::bad_alloc();
    if (index >= hb_face_count(data->blob.get())) throw std::invalid_argument("Invalid font face/index");
    data->face.reset(hb_face_create(data->blob.get(), index));
    data->upem = hb_face_get_upem(data->face.get());
    data->index = index;
    if (hb_face_get_glyph_count(data->face.get()) == 0 || data->upem == 0)
        throw std::invalid_argument("Font has no usable glyphs/units");
    for (const auto& axis : variations) {
        hb_ot_var_axis_info_t info{};
        if (!std::isfinite(axis.value) || !hb_ot_var_find_axis_info(data->face.get(), axis.tag, &info) || axis.value < info.min_value || axis.value > info.max_value)
            throw std::invalid_argument("Invalid font variation coordinate");
        if (std::any_of(data->variations.begin(), data->variations.end(), [&](const auto& prior) { return prior.tag == axis.tag; }))
            throw std::invalid_argument("Duplicate font variation axis");
        data->variations.push_back(axis);
    }
    hb_face_make_immutable(data->face.get());
    data->font.reset(hb_font_create(data->face.get()));
    hb_ot_font_set_funcs(data->font.get());std::vector<hb_variation_t> axes;
    for(const auto& axis:data->variations) axes.push_back({axis.tag,axis.value});
    if(!axes.empty()) hb_font_set_variations(data->font.get(),axes.data(),static_cast<unsigned>(axes.size()));
    hb_font_set_scale(data->font.get(),data->upem,data->upem);
    if(data->synthesis.bold) hb_font_set_synthetic_bold(data->font.get(),0x0AAA / 65536.f,0x0AAA / 65536.f,false);
    if(data->synthesis.italic) hb_font_set_synthetic_slant(data->font.get(),0x0366A / 65536.f);
    hb_font_make_immutable(data->font.get());
    data_ = std::move(data);
}

std::span<const FontVariation> FontFace::variations() const noexcept { return data_->variations; }
FontSynthesis FontFace::synthesis() const noexcept { return data_->synthesis; }
std::span<const std::uint8_t> FontFace::bytes() const noexcept { return data_->bytes; }
std::uint32_t FontFace::index() const noexcept { return data_->index; }
std::uint32_t FontFace::units_per_em() const noexcept { return data_->upem; }

// Never infer mixed-paragraph direction from the first character. The later bidi/
// itemization adapter owns that decision; this API consumes one explicit run only.
ShapedRun shape_run(const FontFace& face, std::string_view text, Twips size, const RunProperties& properties) {
    auto boundaries = grapheme_boundaries(text);
    if(properties.ligatures>LigatureMode::font_default) throw std::invalid_argument("Unknown ligature policy");
    if (size <= 0 || text.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::invalid_argument("Invalid run size/length");
    if(properties.scale_percent<1 || properties.scale_percent>1000 || properties.tracking< -4000 || properties.tracking>4000)
        throw std::invalid_argument("Invalid run scale or tracking");
    if (text.find_first_of("\n\t") != std::string_view::npos)
        throw std::invalid_argument("Line breaks and tabs require paragraph layout");
    if (properties.direction != RunDirection::left_to_right && properties.direction != RunDirection::right_to_left)
        throw std::invalid_argument("Invalid run direction");
    if (properties.script.size() != 4 || !std::all_of(properties.script.begin(), properties.script.end(),
            [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }))
        throw std::invalid_argument("Script must be an explicit ISO 15924 tag");
    if (properties.language.empty() || properties.language.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
        properties.language.find('\0') != std::string::npos)
        throw std::invalid_argument("Language must be explicit and without NUL");
    const auto& data = ShapingAccess::data(face);
    const auto& font=data.font;
    hb_font_extents_t extents{};
    if (!hb_font_get_h_extents(font.get(), &extents)) throw std::runtime_error("Font has no horizontal metrics");
    std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)> buffer(hb_buffer_create(), hb_buffer_destroy);
    hb_buffer_set_direction(buffer.get(), properties.direction == RunDirection::left_to_right ? HB_DIRECTION_LTR : HB_DIRECTION_RTL);
    hb_buffer_set_script(buffer.get(), hb_script_from_string(properties.script.data(), 4));
    hb_buffer_set_language(buffer.get(), hb_language_from_string(properties.language.data(), static_cast<int>(properties.language.size())));
    hb_buffer_set_cluster_level(buffer.get(), HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
    if (properties.uppercase) {
        // Give HB original byte clusters, even when the displayed scalar has a
        // different UTF-8 length. Cairo extraction retains the authored text.
        hb_buffer_set_content_type(buffer.get(),HB_BUFFER_CONTENT_TYPE_UNICODE);
        std::size_t byte = 0;
        while (byte < text.size()) {
            utf8proc_int32_t scalar = 0;
            const auto count = utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(text.data()+byte),
                static_cast<utf8proc_ssize_t>(text.size()-byte),&scalar);
            hb_buffer_add(buffer.get(),static_cast<hb_codepoint_t>(utf8proc_toupper(scalar)),static_cast<unsigned>(byte));
            byte += static_cast<std::size_t>(count);
        }
    } else hb_buffer_add_utf8(buffer.get(), text.data(), static_cast<int>(text.size()), 0, static_cast<int>(text.size()));
    std::vector<hb_feature_t> features;
    if(properties.kerning) features.push_back({HB_TAG('k','e','r','n'),*properties.kerning ? 1u : 0u,0,static_cast<unsigned>(-1)});
    if(properties.ligatures!=LigatureMode::font_default) {
        const auto mask=static_cast<unsigned>(properties.ligatures);
        const hb_tag_t tags[]{HB_TAG('l','i','g','a'),HB_TAG('c','l','i','g'),HB_TAG('h','l','i','g'),HB_TAG('d','l','i','g')};
        for(unsigned bit=0;bit<4;++bit) features.push_back({tags[bit],(mask>>bit)&1u,0,static_cast<unsigned>(-1)});
    }
    // Letterspacing must not collapse optional Latin ligatures into one cell.
    // Required joining/mark features remain under the shaper's control.
    if(properties.tracking) for(const auto tag : {HB_TAG('l','i','g','a'),HB_TAG('c','l','i','g'),HB_TAG('d','l','i','g'),HB_TAG('h','l','i','g')})
        features.push_back({tag,0,0,static_cast<unsigned>(-1)});
    hb_shape(font.get(), buffer.get(), features.data(),static_cast<unsigned>(features.size()));
    if (!hb_buffer_allocation_successful(buffer.get())) throw std::bad_alloc();
    const double scale = static_cast<double>(size) / data.upem;
    ShapedRun result{face, std::string(text), size, properties, {}, std::move(boundaries), {},
                     extents.ascender * scale, extents.descender * scale, extents.line_gap * scale};
    // Resolve decoration metrics from the same exact face/variation instance.
    // Missing font-table values use a documented em-relative fallback.
    auto metric = [&](hb_ot_metrics_tag_t tag,double fallback) {
        hb_position_t value = 0;
        return hb_ot_metrics_get_position(font.get(),tag,&value) ? value*scale : fallback;
    };
    result.underline_position = metric(HB_OT_METRICS_TAG_UNDERLINE_OFFSET,-size*.1);
    result.underline_thickness = std::max(1.,std::abs(metric(HB_OT_METRICS_TAG_UNDERLINE_SIZE,size*.05)));
    result.strike_position = metric(HB_OT_METRICS_TAG_STRIKEOUT_OFFSET,size*.3);
    result.strike_thickness = std::max(1.,std::abs(metric(HB_OT_METRICS_TAG_STRIKEOUT_SIZE,size*.05)));
    unsigned count = 0;
    const auto* info = hb_buffer_get_glyph_infos(buffer.get(), &count);
    const auto* positions = hb_buffer_get_glyph_positions(buffer.get(), nullptr);
    result.glyphs.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        result.glyphs.push_back({info[i].codepoint, info[i].cluster,
            positions[i].x_advance * scale, positions[i].y_advance * scale,
            positions[i].x_offset * scale, positions[i].y_offset * scale});
        unsigned caret_count = 0;
        const auto total = hb_ot_layout_get_ligature_carets(font.get(), HB_DIRECTION_LTR,
            info[i].codepoint, 0, &caret_count, nullptr);
        if (total != 0) {
            std::vector<hb_position_t> carets(total);
            caret_count = total;
            hb_ot_layout_get_ligature_carets(font.get(), HB_DIRECTION_LTR,
                info[i].codepoint, 0, &caret_count, carets.data());
            for (unsigned j = 0; j < caret_count; ++j)
                result.glyphs.back().ligature_carets.push_back(carets[j] * scale);
        }
        if (info[i].codepoint == 0) result.missing_clusters.push_back(info[i].cluster);
    }
    std::sort(result.missing_clusters.begin(), result.missing_clusters.end());
    result.missing_clusters.erase(std::unique(result.missing_clusters.begin(), result.missing_clusters.end()),
                                  result.missing_clusters.end());
    // Scale positioned outlines/advances together. Tracking belongs to the end of
    // a grapheme cluster, never between its base/marks; no trailing gap by default.
    const double horizontal=properties.scale_percent/100.;
    for(auto& glyph : result.glyphs) {
        glyph.advance_x*=horizontal; glyph.offset_x*=horizontal;
        for(auto& caret : glyph.ligature_carets) caret*=horizontal;
    }
    if(properties.tracking) for(std::size_t i=0;i<result.glyphs.size();) {
        double advance=0; std::size_t end=i;
        while(end<result.glyphs.size() && result.glyphs[end].cluster==result.glyphs[i].cluster)
            advance+=result.glyphs[end++].advance_x;
        if(end<result.glyphs.size() || properties.trailing_tracking)
            result.glyphs[end-1].advance_x+=std::max(-advance,double(properties.tracking));
        i=end;
    }
    return result;
}

} // namespace turjan
