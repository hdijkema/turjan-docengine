// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/layout.h"
#include "table_pagination.h"
#include "table_measurement.h"
#include "paragraph_spacing.h"
#include "note_layout.h"
#include "math_layout.h"
#include "footnote_layout.h"
#include "page_stories.h"
#include "field_pagination.h"
#include "field_layout.h"
#include "column_layout.h"
#include "frame_layout.h"
#include "paragraph_cache.h"
#include "layout_flow.h"
#include <fribidi.h>
#include <linebreak.h>
#include <hb.h>
#include <utf8proc.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <tuple>

namespace turjan {
namespace {
using detail::paragraph_lines;
void check_cancel(std::stop_token stop) { if (stop.stop_requested()) throw LayoutCancelled{}; }
const FontBinding& binding_for(const CharacterStyle& style, const std::vector<FontBinding>& bindings);
struct Item {
    std::size_t first, last, scalar;
    hb_script_t script;
    std::size_t font;
    const FontBinding* binding;
    Twips size;
    const CharacterStyle* style;
    const NoteLabel* reference=nullptr;
    const AnchoredObject* image=nullptr;
};
struct ParagraphInput {
    const Paragraph& paragraph;
    const std::vector<FontBinding>& fonts;
    const LayoutOptions& options;
    std::stop_token cancellation;
    std::vector<FriBidiChar> scalars;
    std::vector<std::size_t> offsets;
    std::vector<FriBidiCharType> types;
    std::vector<FriBidiLevel> levels;
    std::vector<Item> items;
    std::vector<std::size_t> boundaries;
    std::vector<char> breaks;
    std::vector<NoteLabel> inline_labels;
    const detail::NoteFlow* notes;
    FriBidiParType base = FRIBIDI_PAR_ON;
    ParagraphInput(const Paragraph& paragraph, const std::vector<FontBinding>& fonts, const LayoutOptions& options, std::stop_token stop,const detail::NoteFlow* notes=nullptr);
    LineBox line(std::size_t first, std::size_t last, double initial, double justify = 0,double fit_tracking=0) const;
};

RunProperties properties(hb_script_t script, FriBidiLevel level, const std::string& language) {
    char tag[4];
    hb_tag_to_string(hb_script_to_iso15924_tag(script), tag);
    return {level & 1 ? RunDirection::right_to_left : RunDirection::left_to_right, std::string(tag, 4), language};
}

// Keep scalar offsets, graphemes, bidi levels and UAX14 opportunities distinct.
// Fallback chooses an entire grapheme; no surrogate/mark half is sent to another face.
ParagraphInput::ParagraphInput(const Paragraph& p, const std::vector<FontBinding>& f, const LayoutOptions& o, std::stop_token token,const detail::NoteFlow* flow)
    : paragraph(p), fonts(f), options(o), cancellation(token), boundaries(flow && (flow->references.contains(p.id) || flow->pictures.contains(p.id) || flow->fields.contains(p.id)) ? editing_boundaries(flow->state,p.id) : grapheme_boundaries(p.text)), breaks(p.text.size()), notes(flow) {
    if (p.text.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("Paragraph exceeds the layout decoder range");
    std::size_t byte = 0;
    while (byte < p.text.size()) {
        check_cancel(cancellation);
        utf8proc_int32_t codepoint = 0;
        const auto count = utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(p.text.data() + byte),
                                           static_cast<utf8proc_ssize_t>(p.text.size() - byte), &codepoint);
        if ((codepoint < 0x20 && codepoint != '\n' && codepoint != '\t' && codepoint != '\f') || codepoint == 0x85 ||
            codepoint == 0x2028 || codepoint == 0x2029)
            throw std::invalid_argument("This layout profile supports LF/TAB, not other break controls or discretionary hyphens");
        offsets.push_back(byte);
        scalars.push_back(static_cast<FriBidiChar>(codepoint));
        byte += static_cast<std::size_t>(count);
    }
    offsets.push_back(byte);
    types.resize(scalars.size());
    levels.resize(scalars.size());
    if (o.direction == BaseDirection::left_to_right) base = FRIBIDI_PAR_LTR;
    if (o.direction == BaseDirection::right_to_left) base = FRIBIDI_PAR_RTL;
    if (!scalars.empty()) {
        const auto count = static_cast<FriBidiStrIndex>(scalars.size());
        fribidi_get_bidi_types(scalars.data(), count, types.data());
        // Authored LF is a soft line break in this paragraph, not a new bidi paragraph.
        for (std::size_t i = 0; i < scalars.size(); ++i) if ((scalars[i] == '\n' || scalars[i] == '\f')) types[i] = FRIBIDI_TYPE_WS;
        std::vector<FriBidiBracketType> brackets(scalars.size());
        fribidi_get_bracket_types(scalars.data(), count, types.data(), brackets.data());
        if (!fribidi_get_par_embedding_levels_ex(types.data(), brackets.data(), count, &base, levels.data()))
            throw std::runtime_error("Bidi paragraph analysis failed");
        set_linebreaks_utf8(reinterpret_cast<const utf8_t*>(p.text.data()), p.text.size(), o.language.c_str(), breaks.data());
    }
    if (p.text.find('\t') != std::string::npos && std::any_of(levels.begin(), levels.end(), [](auto l) { return l & 1; }))
        throw std::invalid_argument("RTL tabs are outside the initial layout profile");
    const std::vector<NoteLabel>* references=nullptr;
    if(notes) {
        if(const auto at=notes->references.find(p.id);at!=notes->references.end()) inline_labels=at->second;
        if(const auto at=notes->fields.find(p.id);at!=notes->fields.end()) inline_labels.insert(inline_labels.end(),at->second.begin(),at->second.end());
        if(!inline_labels.empty()) references=&inline_labels;
    }
    // U+FFFC normally permits contingent breaks. A note marker belongs to its
    // preceding word, unless an authored space/tab/soft break separates it.
    if(references) for(const auto& note:*references) if(const auto at=note.at.byte_offset;at && p.text[at-1]!=' ' && p.text[at-1]!='\t' && p.text[at-1]!='\n')
        breaks[at-1]=LINEBREAK_NOBREAK;
    if(notes && (references || notes->prefixes.contains(p.id)) && std::any_of(levels.begin(),levels.end(),[](auto level) {return level&1;}))
        throw std::invalid_argument("Bidi note markers require a later layout profile");
    hb_script_t previous = HB_SCRIPT_LATIN;
    for (std::size_t i = 0; i + 1 < boundaries.size(); ++i) {
        check_cancel(cancellation);
        const auto first = boundaries[i], last = boundaries[i + 1];
        const auto scalar = static_cast<std::size_t>(std::lower_bound(offsets.begin(), offsets.end(), first) - offsets.begin());
        auto script = hb_unicode_script(hb_unicode_funcs_get_default(), scalars[scalar]);
        if (script == HB_SCRIPT_COMMON || script == HB_SCRIPT_INHERITED || script == HB_SCRIPT_UNKNOWN) {
            script = previous;
            if (items.empty()) {
                for (std::size_t j = scalar + 1; j < scalars.size(); ++j) {
                    const auto next = hb_unicode_script(hb_unicode_funcs_get_default(), scalars[j]);
                    if (next != HB_SCRIPT_COMMON && next != HB_SCRIPT_INHERITED && next != HB_SCRIPT_UNKNOWN) { script = next; break; }
                }
            }
        }
        previous = script;
        const NoteLabel* reference=nullptr;
        if(references) for(const auto& value:*references) if(value.at.byte_offset==first) {reference=&value;break;}
        if(reference) script=HB_SCRIPT_LATIN;
        const auto* image=notes ? notes->image_at(p.id,first) : nullptr;
        const auto& style = character_style_at(p, first);
        const auto& b = binding_for(style, fonts);
        std::size_t chosen = 0;
        if (!image && p.text[first] != '\t' && p.text[first] != '\n' && p.text[first] != '\f') {
            const auto text = reference ? std::string_view(reference->text) : std::string_view(p.text).substr(first, last - first);
            for (; chosen < b.faces.size(); ++chosen)
                if (shape_run(b.faces[chosen], text, style.size,
                    {levels[scalar]&1 ? RunDirection::right_to_left : RunDirection::left_to_right,
                     properties(script,levels[scalar],o.language).script,o.language,style.all_caps || style.small_caps}).missing_clusters.empty()) break;
            if (chosen == b.faces.size())
                throw std::runtime_error("No supplied font covers paragraph " + std::to_string(p.id) + " byte " + std::to_string(first));
        }
        auto size = style.script == ScriptPosition::normal ? style.size : std::max<Twips>(1,static_cast<Twips>(std::int64_t(style.size)*65/100));
        // Deterministic synthetic small capitals retain full-size original capitals.
        if (style.small_caps && utf8proc_islower(static_cast<utf8proc_int32_t>(scalars[scalar])))
            size = std::max<Twips>(1,static_cast<Twips>(std::int64_t(size)*80/100));
        items.push_back({first,last,scalar,script,chosen,&b,size,&style,reference,image});
    }
}

// Associate each grapheme with visual pen edges. Prefer GDEF ligature carets;
// otherwise evenly divide the cluster and label those internal stops approximate.
void geometry(LineBox& line, const PlacedRun& placed) {
    const auto& run = placed.shaped;
    const bool rtl = run.properties.direction == RunDirection::right_to_left;
    std::vector<std::size_t> logical;
    for (const auto& glyph : run.glyphs) logical.push_back(glyph.cluster);
    logical.push_back(run.text.size());
    std::sort(logical.begin(), logical.end());
    logical.erase(std::unique(logical.begin(), logical.end()), logical.end());
    double pen = placed.x;
    for (std::size_t g = 0; g < run.glyphs.size();) {
        const auto start = g;
        const auto first = run.glyphs[g].cluster;
        double advance = 0;
        while (g < run.glyphs.size() && run.glyphs[g].cluster == first) advance += run.glyphs[g++].advance_x;
        const auto last = *std::upper_bound(logical.begin(), logical.end(), first);
        std::vector<std::size_t> bytes;
        for (auto boundary : run.graphemes) if (boundary >= first && boundary <= last) bytes.push_back(boundary);
        if (bytes.size() < 2) throw std::runtime_error("Shaping cluster is not a grapheme extent");
        const auto pieces = bytes.size() - 1;
        std::vector<double> edges(pieces + 1);
        for (std::size_t i = 0; i <= pieces; ++i) edges[i] = advance * static_cast<double>(i) / pieces;
        bool approximate = pieces > 1;
        if (g == start + 1 && run.glyphs[start].ligature_carets.size() + 1 == pieces) {
            const auto& carets = run.glyphs[start].ligature_carets;
            bool valid = true;
            double previous = 0;
            for (auto value : carets) {
                value += run.glyphs[start].offset_x;
                if (value <= previous || value >= advance) valid = false;
                previous = value;
            }
            if (valid) {
                for (std::size_t i = 0; i < carets.size(); ++i) edges[i + 1] = carets[i] + run.glyphs[start].offset_x;
                approximate = false;
            }
        }
        for (std::size_t i = 0; i <= pieces; ++i)
            line.carets.push_back({placed.first + bytes[i], pen + edges[rtl ? pieces - i : i], approximate && i != 0 && i != pieces});
        for (std::size_t i = 0; i < pieces; ++i) {
            const auto a = pen + edges[rtl ? pieces - i : i];
            const auto b = pen + edges[rtl ? pieces - i - 1 : i + 1];
            line.clusters.push_back({placed.first + bytes[i], placed.first + bytes[i + 1], std::min(a, b), std::max(a, b)});
        }
        pen += advance;
    }
}

// Reorder after selecting a line, then shape logical runs in that visual order.
// Tabs/justification are layout spacing; no renderer gets to reshape these glyphs.
LineBox ParagraphInput::line(std::size_t first, std::size_t last, double initial, double justify,double fit_tracking) const {
    check_cancel(cancellation);
    auto visible = last;
    while (visible > first && paragraph.text[visible - 1] == ' ') --visible;
    const auto final_tab=visible ? paragraph.text.rfind('\t',visible-1) : std::string::npos;
    const auto justify_from=final_tab!=std::string::npos && final_tab>=first ? final_tab+1 : first;
    LineBox output{paragraph.id, first, last, 0, 0, 0, 0, 0, {}, {}, {}};
    const auto& empty_style = character_style_at(paragraph, first);
    const auto empty = shape_run(binding_for(empty_style, fonts).faces.front(), "", empty_style.size);
    double ascender = empty.ascender+std::max<Twips>(0,empty_style.baseline_raise);
    double descent = -empty.descender+std::max<Twips>(0,-empty_style.baseline_raise);
    double gap = std::max(0., empty.line_gap);
    struct Segment { std::size_t first, last, font, rank; hb_script_t script; FriBidiLevel level; bool tab; const FontBinding* binding; Twips size; const CharacterStyle* style; const NoteLabel* reference; const AnchoredObject* image; };
    std::vector<Segment> segments;
    if (visible != first) {
        const auto begin = static_cast<std::size_t>(std::lower_bound(offsets.begin(), offsets.end(), first) - offsets.begin());
        const auto end = static_cast<std::size_t>(std::lower_bound(offsets.begin(), offsets.end(), visible) - offsets.begin());
        auto work = levels;
        std::vector<FriBidiStrIndex> map(scalars.size());
        std::iota(map.begin(), map.end(), 0);
        if (!fribidi_reorder_line(0, types.data(), static_cast<FriBidiStrIndex>(end - begin),
                static_cast<FriBidiStrIndex>(begin), base, work.data(), nullptr, map.data()))
            throw std::runtime_error("Bidi line reordering failed");
        std::vector<std::size_t> ranks(scalars.size());
        for (std::size_t i = begin; i < end; ++i) ranks[map[i]] = i;
        for (const auto& item : items) {
            if (item.first < first || item.first >= visible) continue;
            const auto level = work[item.scalar];
            const bool tab = paragraph.text[item.first] == '\t';
            if (!segments.empty() && !tab && !segments.back().tab && !item.reference && !segments.back().reference && !item.image && !segments.back().image && segments.back().last == item.first &&
                segments.back().font == item.font && segments.back().binding == item.binding && segments.back().size == item.size && segments.back().level == level && segments.back().script == item.script && *segments.back().style == *item.style) {
                segments.back().last = item.last;
                segments.back().rank = std::min(segments.back().rank, ranks[item.scalar]);
            } else segments.push_back({item.first, item.last, item.font, ranks[item.scalar], item.script, level, tab, item.binding, item.size, item.style,item.reference,item.image});
        }
        std::sort(segments.begin(), segments.end(), [](const auto& a, const auto& b) { return a.rank < b.rank; });
    }
    double pen = 0;
    if(first==0 && notes) if(const auto at=notes->prefixes.find(paragraph.id);at!=notes->prefixes.end()) {
        Paragraph marker{paragraph.id,at->second.text,paragraph.style};marker.style.character=at->second.reference_style;
        marker.style.layout.line_spacing={}; // Apply paragraph leading once, after combining all natural font metrics.
        auto prefix=ParagraphInput(marker,fonts,options,cancellation).line(0,marker.text.size(),0);
        pen=prefix.width;ascender=std::max(ascender,prefix.baseline);
        descent=std::max(descent,prefix.height-prefix.baseline);
        for(auto& run:prefix.runs) {run.first=0;run.generated=true;output.runs.push_back(std::move(run));}
    }
    for (std::size_t segment_index=0;segment_index<segments.size();++segment_index) {
        const auto& segment=segments[segment_index];
        if (segment.style->hidden) {
            // Hidden text remains addressable, but contributes neither glyphs,
            // width nor font metrics to the default screen/print layout.
            for (auto byte : boundaries) if (byte >= segment.first && byte <= segment.last)
                output.carets.push_back({byte,pen});
            output.clusters.push_back({segment.first,segment.last,pen,pen});
            continue;
        }
        if(segment.image) {
            const auto& image=*segment.image;
            if(image.kind==AnchoredKind::math) {
                auto math=detail::shape_math(*image.math,*segment.binding,*segment.style);const auto width=math.width;
                ascender=std::max(ascender,math.ascent);descent=std::max(descent,math.descent);
                for(auto& run:math.runs) {run.x+=pen;run.first=segment.first;output.runs.push_back(std::move(run));}
                for(auto& rule:math.rules) {rule.x+=pen;output.rules.push_back(rule);}
                output.carets.push_back({segment.first,pen});output.carets.push_back({segment.last,pen+width});
                output.clusters.push_back({segment.first,segment.last,pen,pen+width});pen+=width;continue;
            }
            const double width=image.geometry.width,height=image.geometry.height;
            ascender=std::max(ascender,height);
            output.images.push_back({image.id,pen,width,height,image.image});
            output.carets.push_back({segment.first,pen});output.carets.push_back({segment.last,pen+width});
            output.clusters.push_back({segment.first,segment.last,pen,pen+width});pen+=width;continue;
        }
        if (segment.tab) {
            // Tabs have geometry without painted glyphs; their font still sets line metrics.
            const auto metrics = shape_run(segment.binding->faces[segment.font], "", segment.size);
            ascender = std::max(ascender, metrics.ascender+segment.style->baseline_raise);
            descent = std::max(descent, -metrics.descender-segment.style->baseline_raise);
            gap = std::max(gap, metrics.line_gap);
            double next = (std::floor((initial + pen) / options.default_tab) + 1) * options.default_tab;
            for (auto tab : paragraph.style.layout.tabs)
                if (tab > initial + pen) { next = tab; break; }
            std::optional<AlignedTab> aligned;
            for(const auto& stop:paragraph.style.layout.aligned_tabs) if(stop.position>initial+pen && (!aligned || stop.position<aligned->position)) aligned=stop;
            if(aligned) {
                // The next authored stop beats default-grid tabs; measure only the
                // following tab field, excluding later fields and soft breaks.
                double following_width=0;
                for(std::size_t n=segment_index+1;n<segments.size() && !segments[n].tab;++n) {
                    const auto& field=segments[n];
                    if(field.image) following_width+=field.image->geometry.width;
                    else if(!field.style->hidden) {
                        auto settings=properties(field.script,field.level,options.language);
                        settings.scale_percent=field.style->scale_percent;settings.tracking=field.style->tracking;settings.ligatures=field.style->ligatures;
                        const auto shaped=shape_run(field.binding->faces[field.font],std::string_view(paragraph.text).substr(field.first,field.last-field.first),field.size,settings);
                        for(const auto& glyph:shaped.glyphs) following_width+=glyph.advance_x;
                    }
                }
                const auto ordinary=std::find_if(paragraph.style.layout.tabs.begin(),paragraph.style.layout.tabs.end(),[&](auto tab) {return tab>initial+pen;});
                if(ordinary==paragraph.style.layout.tabs.end() || aligned->position<*ordinary)
                    next=std::max(initial+pen,double(aligned->position)-following_width*(aligned->alignment==TabAlignment::center ? .5 : 1));
            }
            const auto target = next - initial;
            output.carets.push_back({segment.first, pen});
            output.carets.push_back({segment.last, target});
            output.clusters.push_back({segment.first, segment.last, pen, target});
            pen = target;
            continue;
        }
        auto settings = properties(segment.script,segment.level,options.language);
        settings.uppercase = segment.style->all_caps || segment.style->small_caps;
        settings.scale_percent=segment.style->scale_percent;
        settings.tracking=segment.style->tracking;
        settings.ligatures=segment.style->ligatures;
        if(segment.style->kerning==KerningMode::disabled) settings.kerning=false;
        if(segment.style->kerning==KerningMode::threshold) settings.kerning=segment.style->size>=segment.style->kerning_minimum;
        auto following=segment_index+1;
        while(following<segments.size() && segments[following].style->hidden) ++following;
        settings.trailing_tracking=following<segments.size() && !segments[following].tab;
        const auto source_text=segment.reference ? std::string_view(segment.reference->text) : std::string_view(paragraph.text).substr(segment.first,segment.last-segment.first);
        const bool hyphen=!segment.reference && segment.last==last && last<paragraph.text.size() && paragraph.text[last]!='\n' && source_text.ends_with("\xc2\xad");
        std::string displayed(source_text);if(hyphen) displayed.replace(displayed.size()-2,2,"-");
        auto shaped=shape_run(segment.binding->faces[segment.font],displayed,segment.size,settings);
        if(hyphen) {shaped.text=source_text;shaped.graphemes=grapheme_boundaries(source_text);}
        if (!shaped.missing_clusters.empty()) throw std::runtime_error("Contextual shaping exposed uncovered text");
        const auto script_shift = segment.style->script == ScriptPosition::superscript ? -segment.style->size*.35 :
            segment.style->script == ScriptPosition::subscript ? segment.style->size*.2 : 0.;
        const auto shift=script_shift-segment.style->baseline_raise;
        ascender = std::max(ascender, shaped.ascender-shift);
        descent = std::max(descent, -shaped.descender+shift);
        gap = std::max(gap, shaped.line_gap);
        if (justify > 0) {
            for (std::size_t i = 0; i < shaped.glyphs.size(); ++i) {
                auto& glyph = shaped.glyphs[i];
                const bool group_end = i + 1 == shaped.glyphs.size() || shaped.glyphs[i + 1].cluster != glyph.cluster;
                if (group_end && segment.first+glyph.cluster>=justify_from && shaped.text[glyph.cluster] == ' ') glyph.advance_x += justify;
            }
        }
        // A fitting expansion adds space between complete visual glyph clusters,
        // never inside a combining group, and keeps the outline matrix unchanged.
        if(fit_tracking>0) for(std::size_t g=0;g<shaped.glyphs.size();++g) {
            const bool end=g+1==shaped.glyphs.size() || shaped.glyphs[g+1].cluster!=shaped.glyphs[g].cluster;
            if(end && (g+1<shaped.glyphs.size() || following<segments.size())) shaped.glyphs[g].advance_x+=fit_tracking;
        }
        double advance = 0;
        for (const auto& glyph : shaped.glyphs) advance += glyph.advance_x;
        output.runs.push_back({segment.first, std::move(shaped), pen, *segment.style, shift});
        if(segment.reference) {
            output.runs.back().generated=true;
            const bool rtl=segment.level&1;
            output.carets.push_back({segment.first,pen+(rtl ? advance : 0)});
            output.carets.push_back({segment.last,pen+(rtl ? 0 : advance)});
            output.clusters.push_back({segment.first,segment.last,pen,pen+advance});
        } else geometry(output, output.runs.back());
        pen += advance;
    }
    if (segments.empty()) {
        output.runs.push_back({first, empty, pen, empty_style});
        output.carets.push_back({first, pen});
    }
    // Authored trailing spaces retain caret offsets but collapse at the logical
    // line end; they cannot force a word to wrap just because its next space does.
    double end_x = 0;
    for (const auto& stop : output.carets) if (stop.byte_offset == visible) end_x = stop.x;
    for (auto boundary : boundaries)
        if (boundary > visible && boundary <= last) {
            output.carets.push_back({boundary, end_x});
            const auto prior = *std::prev(std::lower_bound(boundaries.begin(), boundaries.end(), boundary));
            output.clusters.push_back({prior, boundary, end_x, end_x});
        }
    // Collapsed trailing whitespace keeps zero visual advance but still carries
    // authored font metrics, including a larger selected space at a line end.
    for (const auto& item : items) if (item.first >= visible && item.first < last) {
        if (item.style->hidden) continue;
        const auto metrics = shape_run(item.binding->faces[item.font], "", item.size);
        ascender = std::max(ascender, metrics.ascender+item.style->baseline_raise);
        descent = std::max(descent, -metrics.descender-item.style->baseline_raise);
        gap = std::max(gap, metrics.line_gap);
    }
    output.width = pen;
    output.height = ascender + descent + gap;
    output.baseline = ascender;
    if (!(output.height > 0) || !std::isfinite(output.height)) throw std::runtime_error("Invalid font line metrics");
    // Keep natural metrics as the shared authority. Additional leading is split
    // around ink; an undersized exact box is bottom-aligned and clipped in output.
    const auto& spacing=paragraph.style.layout.line_spacing;
    const double natural=output.height;
    if(spacing.rule==LineSpacingRule::multiple) {
        if(spacing.value!=240) output.height=natural*spacing.value/240.;
    }
    else if(spacing.rule==LineSpacingRule::at_least) output.height=std::max(natural,double(spacing.value));
    else { output.height=spacing.value; output.clip_to_line=true; }
    const double extra=output.height-natural;
    output.baseline+=spacing.rule==LineSpacingRule::exact && extra<0 ? extra : extra/2;
    return output;
}

const FontBinding& binding_for(const CharacterStyle& style, const std::vector<FontBinding>& bindings) {
    for (const auto& binding : bindings)
        if (binding.family == style.family && binding.bold == style.bold && binding.italic == style.italic) return binding;
    throw std::invalid_argument("No supplied font binding for authored style: " + style.family);
}

// Translate only canonical geometry. Drawing/export and hit testing consume it
// directly; viewport scale is deliberately absent from layout inputs.
void place(LineBox& line, double left, double top) {
    line.left = left;
    line.top = top;
    line.baseline += top;
    for (auto& run : line.runs) run.x += left;
    for (auto& image : line.images) image.x += left;
    for (auto& rule : line.rules) rule.x += left;
    for (auto& stop : line.carets) stop.x += left;
    for (auto& box : line.clusters) {
        box.left += left;
        box.right += left;
    }
}
// Word's tab suffix follows the marker's actual advance. A hanging label can
// already end before the paragraph text; zero-hanging headings need a first-line
// text offset rather than painting their number over the heading itself.
double list_text_indent(const ParagraphLayout& style,double marker_width,const LayoutOptions& options) {
    const auto after=style.left_indent+style.first_line_indent+marker_width;
    double next=(std::floor(after/options.default_tab)+1)*options.default_tab;
    std::optional<double> authored;
    for(auto position:style.tabs) if(position>after && (!authored || position<*authored)) authored=position;
    for(const auto& stop:style.aligned_tabs) if(stop.position>after && (!authored || stop.position<*authored)) authored=stop.position;
    if(authored) next=*authored;
    return std::max(0.,next-style.left_indent);
}
using detail::shift_line;
// Shared line breaking for body paragraphs and cell paragraphs. Horizontal
// coordinates are final; callers supply vertical flow/pagination without reflow.
} // namespace
std::vector<LineBox> detail::paragraph_lines(const Paragraph& p, const std::vector<FontBinding>& fonts,
    const LayoutOptions& options, double origin, double width,
    std::vector<LayoutIssue>& issues, std::stop_token stop,const CellOptions* cell,const detail::NoteFlow* notes,const detail::ParagraphWrap* wrap) {
    check_cancel(stop);auto* cache=notes ? notes->cache : nullptr;const auto initial_issues=issues.size();
    if(cache) if(auto reused=cache->get(p,origin,width,cell,notes,wrap,issues)) return std::move(*reused);
    if(notes && notes->retained_cache) if(auto reused=notes->retained_cache->reuse(p,origin,width,cell,notes,wrap,issues)) {++notes->reused_paragraphs;return std::move(*reused);}
    if(notes) {
        if(notes->restart_budget) {
            auto& budget=*notes->restart_budget;
            if(!budget.paragraphs || p.text.size()>budget.bytes) throw LayoutCancelled{};
            --budget.paragraphs;budget.bytes-=p.text.size();
        }
        ++notes->measured_paragraphs;
    }
    if(auto fields=detail::standalone_field_lines(p,fonts,options,origin,width,issues,stop,cell,notes)) return std::move(*fields);
    std::vector<LineBox> lines;
    validate_style(p.style);
    validate_character_spans(p);
    const auto& style = p.style.layout;
    const auto* equation=notes && p.text==note_reference_character ? notes->image_at(p.id,0) : nullptr;
    const bool display_equation=equation && equation->math && equation->math->kind==MathKind::display_equation;
    ParagraphInput input(p, fonts, options, stop,notes);
    if(p.list && FRIBIDI_IS_RTL(input.base)) throw std::invalid_argument("RTL lists require the later numbering profile");
    double list_indent=0;
    if(p.list && notes && notes->list_markers.contains(p.id)) {
        Paragraph marker{p.id,notes->list_markers.at(p.id),p.style};marker.style.character=find_list(notes->state,p.list).marker.value_or(p.style.character);
        const auto shaped=ParagraphInput(marker,fonts,options,stop).line(0,marker.text.size(),0);
        list_indent=list_text_indent(style,shaped.width,options);
    }
    std::size_t first = wrap ? wrap->first_byte : 0;
    double flow_height=0;
    bool complete = false;
    while (!complete) {
        const auto lf = p.text.find_first_of("\n\f", first);
        const auto end = lf == std::string::npos ? p.text.size() : lf;
        const double indent = first == 0 ? (p.list ? list_indent : style.first_line_indent) : 0;
        double band_left=origin,band_right=origin+width;
        if(wrap && !wrap->exclusions.empty()) {
            // Conservatively reserve the tallest atom on this logical source
            // line before choosing a side; never place an equation into a float.
            const auto natural=input.line(first,end,indent).height;
            const auto top=wrap->top+flow_height;
            for(const auto& box:wrap->exclusions) if(top<box.y+box.height && top+natural>box.y) {
                const auto left_width=std::max(0.,std::min(band_right,box.x)-band_left);
                const auto right_width=std::max(0.,band_right-std::max(band_left,box.x+box.width));
                if(std::max(left_width,right_width)<720) continue; // Full-width exclusions use vertical displacement.
                if(right_width>=left_width) band_left=std::max(band_left,box.x+box.width);
                else band_right=std::min(band_right,box.x);
            }
        }
        const double left = band_left + style.left_indent + indent;
        const double available = band_right - style.right_indent - left;
        if (!(available > 0)) throw std::invalid_argument("Paragraph indents leave no usable line width");
        std::size_t chosen = first;
        const bool unbroken=cell && (!cell->wrap_text || cell->fit_text);
        if(unbroken) chosen=end;
        if(!unbroken) for (auto boundary : input.boundaries) {
            if (boundary <= first || boundary > end) continue;
            if (boundary != end && input.breaks[boundary - 1] != LINEBREAK_ALLOWBREAK && input.breaks[boundary - 1] != LINEBREAK_MUSTBREAK) continue;
            if (input.line(first, boundary, indent).width > available) break;
            chosen = boundary;
        }
        if (chosen == first && first != end) {
            for (auto boundary : input.boundaries) {
                if (boundary <= first || boundary > end) continue;
                const auto measured = input.line(first, boundary, indent).width;
                if (measured > available && chosen != first) break;
                chosen = boundary;
                if (measured > available) break;
            }
        }
        auto line = input.line(first, chosen, indent);
        // Observed Word expansion preserves glyph widths and increases spacing.
        // Compression retains derived outline scaling; explicit LF stays structural.
        if(cell && cell->fit_text && line.width>0) {
            std::size_t groups=0;
            for(const auto& run:line.runs) for(std::size_t g=0;g<run.shaped.glyphs.size();++g)
                if(g+1==run.shaped.glyphs.size() || run.shaped.glyphs[g+1].cluster!=run.shaped.glyphs[g].cluster) ++groups;
            const bool tabs=p.text.find('\t',first)<chosen;
            if(line.width<available && groups>1 && !tabs) {
                line=input.line(first,chosen,indent,0,(available-line.width)/(groups-1));
            } else {
                const double factor=available/line.width;
                for(auto& run:line.runs) {
                    run.x*=factor; run.inline_scale*=factor;
                    for(auto& glyph:run.shaped.glyphs) { glyph.advance_x*=factor; glyph.offset_x*=factor; }
                }
                for(auto& caret:line.carets) caret.x*=factor;
                for(auto& cluster:line.clusters) { cluster.left*=factor; cluster.right*=factor; }
                line.width=available;
            }
        }
        if (style.alignment == Alignment::justified && chosen < end) {
            auto visible = chosen;
            while (visible > first && p.text[visible - 1] == ' ') --visible;
            const auto tab=visible ? p.text.rfind('\t',visible-1) : std::string::npos;
            const auto from=tab!=std::string::npos && tab>=first ? tab+1 : first;
            const auto spaces = static_cast<std::size_t>(std::count(p.text.begin() + from, p.text.begin() + visible, ' '));
            if (spaces) line = input.line(first, chosen, indent, std::max(0., available - line.width) / spaces);
        }
        if (line.width > available + .001) issues.push_back({LayoutIssueKind::horizontal_overflow, {p.id, first}});
        double shift = 0;
        if (style.alignment == Alignment::center || display_equation) shift = (available - line.width) / 2;
        if (style.alignment == Alignment::right && !display_equation) shift = available - line.width;
        place(line, left + shift, 0);
        if(style.background!=automatic_color) {line.background=style.background;line.background_band=HorizontalClip{band_left+style.left_indent,band_right-style.right_indent};}
        // A trailing hard break retains its end caret on the new page without
        // inserting a second empty text line before the following paragraph.
        if(first==p.text.size() && first && p.text[first-1]=='\f') {line.height=0;line.baseline=0;}
        line.page_break_after=chosen==end && lf!=std::string::npos && p.text[lf]=='\f';
        flow_height+=line.height;
        lines.push_back(std::move(line));
        if (chosen < end) first = chosen;
        else if (lf != std::string::npos) first = lf + 1;
        else complete = true;
    }
    if(cache) cache->put(p,origin,width,cell,notes,wrap,lines,std::span<const LayoutIssue>{issues}.subspan(initial_issues));
    return lines;
}

namespace {
// Measure each footnote once through the same paragraph shaper, preserving its
// own spacing/source story. Footer trials later copy only cursor metadata.
std::vector<detail::FootnoteText> footnote_texts(const detail::NoteFlow& notes,const std::vector<FontBinding>& fonts,
    const LayoutOptions& options,std::vector<LayoutIssue>& issues,std::stop_token stop,double left,double width) {
    std::vector<detail::FootnoteText> result;
    for(const auto& note:notes.footnotes) {
        const auto& story=find_story(notes.state,find_object(notes.state,note.note).content);
        const auto spacing=detail::paragraph_spacings(notes.state,story);
        detail::FootnoteText text{note.note,{},{}};
        for(std::size_t n=0;n<story.blocks.size();++n) {
            const auto& p=find_paragraph(notes.state,story.blocks[n].id);
            if(p.style.layout.page_break_before) throw std::invalid_argument("Explicit page breaks in footnotes require a later profile");
            auto lines=paragraph_lines(p,fonts,options,left,width,issues,stop,nullptr,&notes);
            for(std::size_t at=0;at<lines.size();++at) {
                lines[at].story=story.id;
                text.lines.push_back({std::move(lines[at]),at==0 ? spacing[n].before : 0,at+1==lines.size() ? spacing[n].after : 0});
            }
        }
        result.push_back(std::move(text));
    }
    return result;
}

using detail::TableRow;

// Structural minima keep nested tables usable when a containing column shrinks.
// Text itself can still report ordinary horizontal overflow at grapheme boundaries.
std::vector<double> column_minimums(const DocumentState& state,const Table& table,unsigned depth) {
    if(depth>=16) throw std::invalid_argument("Table nesting exceeds 16 levels");
    std::vector<double> result(table.columns,1.);
    // Resolve each picture anchor once, rather than rescanning every bookmark
    // for every picture in every cell while fitting the same table.
    std::unordered_map<BookmarkId,ParagraphId> anchors;
    std::unordered_map<StoryId,double> image_widths;
    for(const auto& bookmark:state.bookmarks) anchors.emplace(bookmark.id,bookmark.range.first.position.paragraph);
    for(const auto& object:state.objects) if(object.kind==AnchoredKind::image && object.inline_reference && (object.image || !object.external_image.empty())) {
        const auto owner=paragraph_story(state,anchors.at(object.anchor));
        image_widths[owner]=std::max(image_widths[owner],double(object.geometry.width));
    }
    const auto spans=table_cell_extents(table);
    for(std::size_t i=0;i<table.cells.size();++i) {
        const auto& a=spans[i];
        const auto& owner=find_story(state,table.cells[i]); const auto m=cell_margins(table,owner);
        double required=m.left+m.right+1.;
        for(const auto& block:owner.blocks) if(block.kind==BlockKind::table) {
            const auto& child=find_table(state,block.id); const auto inner=column_minimums(state,child,depth+1);
            double nested=m.left+m.right+(child.properties.alignment==TableAlignment::left ? child.properties.left_indent : 0);
            for(auto width:inner) nested+=width;
            required=std::max(required,nested);
        }
        // An immutable inline picture is a structural width, not breakable text.
        if(const auto image=image_widths.find(owner.id);image!=image_widths.end()) required=std::max(required,double(m.left+m.right)+image->second);
        double weight=0; for(auto c=a.column;c<a.column+a.columns;++c) weight+=table.column_widths.empty() ? 1. : table.column_widths[c];
        for(auto c=a.column;c<a.column+a.columns;++c) result[c]=std::max(result[c],required*(table.column_widths.empty() ? 1. : table.column_widths[c])/weight);
    }
    return result;
}

// Fit preferred widths to the parent and preserve nested minima. Fix constrained
// columns first, then distribute the remaining extent in preferred proportions.
std::vector<double> column_widths(const DocumentState& state,const Table& table,double available,unsigned depth) {
    auto minimum=column_minimums(state,table,depth);
    if(table.column_widths.empty()) {
        const auto equal=available/table.columns;
        for(auto value : minimum) if(equal+0.001<value) throw std::invalid_argument("Table columns leave no room for cell text/nested tables");
        return std::vector<double>(table.columns,equal);
    }
    double preferred=0,required=0;
    for(auto width : table.column_widths) preferred+=width;
    for(auto width : minimum) required+=width;
    double remaining=table.column_widths.empty() ? available : (table.properties.relative_width ? available : std::min(available,preferred));
    if(remaining+0.001<required) throw std::invalid_argument("Table columns leave no room for cell text/nested tables");
    std::vector<double> result(table.columns,0);
    std::vector<bool> fixed(table.columns,false);
    for(;;) {
        double weight=0;
        for(std::size_t c=0;c<table.columns;++c) if(!fixed[c]) weight+=table.column_widths.empty() ? 1. : table.column_widths[c];
        if(weight==0) break;
        bool constrained=false;
        for(std::size_t c=0;c<table.columns;++c) if(!fixed[c]) {
            const auto share=remaining*(table.column_widths.empty() ? 1. : table.column_widths[c])/weight;
            if(share+0.001<minimum[c]) { result[c]=minimum[c]; fixed[c]=true; constrained=true; }
        }
        if(!constrained) {
            for(std::size_t c=0;c<table.columns;++c) if(!fixed[c]) result[c]=remaining*(table.column_widths.empty() ? 1. : table.column_widths[c])/weight;
            break;
        }
        remaining=table.column_widths.empty() ? available : (table.properties.relative_width ? available : std::min(available,preferred));
        for(std::size_t c=0;c<table.columns;++c) if(fixed[c]) remaining-=result[c];
    }
    return result;
}

// Share vertical inline measurement between layout and intrinsic column fitting.
// Direct paragraphs have independent physical block flow; nested tables do not rotate.
double cell_inline_extent(const DocumentState& document,const Table& table,const TableCellAddress& span,const Story& story,const Paragraph& paragraph,
    double cell_width,const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::stop_token stop,const detail::NoteFlow* notes=nullptr) {
    const auto margins=cell_margins(table,story);
    double budget=0; bool exact=true;
    for(auto r=span.row;r<span.row+span.rows;++r) { const auto h=table_row_height(table,r); budget+=h.value; exact &= h.rule==RowHeightRule::exact; }
    const auto paragraphs=std::count_if(story.blocks.begin(),story.blocks.end(),[](const auto& b) { return b.kind==BlockKind::paragraph; });
    budget=(budget-margins.top-margins.bottom)/std::max<std::ptrdiff_t>(1,paragraphs);
    double natural=paragraph.style.character.size;
    std::vector<LayoutIssue> intrinsic_issues;
    for(const auto& line:paragraph_lines(paragraph,fonts,options,0,1e9,intrinsic_issues,stop,nullptr,notes))
        natural=std::max(natural,line.width+paragraph.style.layout.left_indent+paragraph.style.layout.right_indent+std::max<Twips>(0,paragraph.style.layout.first_line_indent));
    const double page_extent=document.page.height-document.page.margin_top-document.page.margin_bottom-margins.top-margins.bottom;
    // Auto rows wrap long rotated text within the cell's available inline span.
    // Intrinsic advance alone can make a small nested row taller than a page.
    // An authored minimum can still request a larger span.
    const auto automatic=std::min(natural,std::max(1.,cell_width-margins.left-margins.right));
    return exact ? std::max(1.,budget) : std::min(std::max(automatic,std::max(0.,budget)),std::max(1.,page_extent));
}

// Direct rotated paragraphs share one cell frame. Paragraph spacing advances
// across columns; it does not stack another full-height frame below the cell.
void rotated_paragraphs(const DocumentState& document,const Story& story,TableRow& flow,double inline_extent,
    const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::vector<LayoutIssue>& issues,std::stop_token stop,const detail::NoteFlow* notes=nullptr) {
    const auto margins=cell_margins(find_table(document,story.owner),story);
    const auto& cell=flow.cells.front();
    const double cross_extent=cell.width-margins.left-margins.right;
    double across=0;
    flow.lines.clear();
    const auto spacing=detail::paragraph_spacings(document,story);
    for(std::size_t index=0;index<story.blocks.size();++index) {
        const auto& block=story.blocks[index];
        const auto& paragraph=find_paragraph(document,block.id);
        if(paragraph.style.layout.page_break_before) throw std::invalid_argument("Page breaks inside a table cell are not supported yet");
        across+=spacing[index].before;
        auto lines=paragraph_lines(paragraph,fonts,options,cell.left+margins.left,inline_extent,issues,stop,&story.cell_options,notes);
        for(auto& line:lines) {
            line.story=story.id; line.top=margins.top+across; line.baseline+=line.top;
            line.rotation={story.text_direction,cell.left+margins.left,double(margins.top),inline_extent,cross_extent};
            across+=line.height; flow.lines.push_back(std::move(line));
        }
        across+=spacing[index].after;
    }
    flow.height=inline_extent+margins.top+margins.bottom;
    if(across>cross_extent+.001 && !flow.lines.empty())
        issues.push_back({LayoutIssueKind::horizontal_overflow,{flow.lines.front().paragraph,0}});
}

// Word's compact auto-row span is useful only when all columns remain visible.
// Probe that one-line span without publishing provisional geometry or issues;
// otherwise preserve the bounded intrinsic flow used for long/narrow content.
bool compact_rotated_flow(const DocumentState& document,const Story& story,TableRow& flow,
    const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::stop_token stop,const detail::NoteFlow* notes=nullptr) {
    double inline_extent=1;
    std::vector<LayoutIssue> trial_issues;
    for(const auto& block:story.blocks) {
        const auto& paragraph=find_paragraph(document,block.id);
        for(const auto& line:paragraph_lines(paragraph,fonts,options,0,1e9,trial_issues,stop,&story.cell_options,notes))
            inline_extent=std::max(inline_extent,line.height);
    }
    auto trial=flow;
    rotated_paragraphs(document,story,trial,inline_extent,fonts,options,trial_issues,stop,notes);
    if(!trial_issues.empty()) return false;
    flow=std::move(trial);
    return true;
}

// Measure nested cells once inside their containing content width. Direct units
// retain flat geometry slices so outer continuation can move intact nested bands.
std::vector<TableRow> table_rows(const DocumentState& document, const Table& table, double left, double width,
    const std::vector<FontBinding>& fonts, const LayoutOptions& options, std::vector<LayoutIssue>& issues,
    std::stop_token stop, unsigned depth = 0,const detail::NoteFlow* notes=nullptr) {
    if (depth >= 16) throw std::invalid_argument("Table nesting exceeds 16 levels");
    const double indent=table.properties.alignment==TableAlignment::left ? table.properties.left_indent : 0;
    const auto widths=column_widths(document,table,detail::table_width_budget(table,width),depth);
    const auto extent=std::accumulate(widths.begin(),widths.end(),0.);
    left+=table.properties.alignment==TableAlignment::center ? (width-extent)/2 : table.properties.alignment==TableAlignment::right ? width-extent : indent;
    const auto spans=table_cell_extents(table);
    std::vector<TableRow> content(table.cells.size());
    std::vector<double> heights(table.rows,0),x(table.columns+1,left);
    for(std::size_t r=0;r<table.rows;++r) heights[r]=table_row_height(table,r).value;
    for(std::size_t c=0;c<table.columns;++c) x[c+1]=x[c]+widths[c];
    for(std::size_t i=0;i<table.cells.size();++i) {
        check_cancel(stop); const auto& a=spans[i]; const auto& story=find_story(document,table.cells[i]);
        auto& flow=content[i]; const auto cell_width=x[a.column+a.columns]-x[a.column];
        const auto cell_left=table.properties.right_to_left ? left+extent-(x[a.column+a.columns]-left) : x[a.column];
        const auto margins=cell_margins(table,story);
        flow.cells.push_back({table.id,story.id,a.row,a.column,cell_left,0,cell_width,0});
        flow.cells[0].rows=a.rows; flow.cells[0].columns=a.columns;
        const bool direct_rotated=story.text_direction!=CellTextDirection::horizontal && story.vertical_alignment==CellVerticalAlignment::top &&
            std::none_of(story.blocks.begin(),story.blocks.end(),[](const auto& block) { return block.kind==BlockKind::table; });
        if(direct_rotated) {
            const bool compact=a.rows==1 && table_row_height(table,a.row).rule==RowHeightRule::automatic &&
                compact_rotated_flow(document,story,flow,fonts,options,stop,notes);
            if(!compact) {
                double inline_extent=1;
                for(const auto& block:story.blocks)
                    inline_extent=std::max(inline_extent,cell_inline_extent(document,table,a,story,find_paragraph(document,block.id),cell_width,fonts,options,stop,notes));
                rotated_paragraphs(document,story,flow,inline_extent,fonts,options,issues,stop,notes);
            }
            if(a.rows==1 && table_row_height(table,a.row).rule!=RowHeightRule::exact) heights[a.row]=std::max(heights[a.row],flow.height);
            continue;
        }
        double height=margins.top;
        const auto spacing=detail::paragraph_spacings(document,story);
        for(std::size_t index=0;index<story.blocks.size();++index) {
            const auto& child=story.blocks[index];
            if(child.kind==BlockKind::table) {
                for(auto& nested:table_rows(document,find_table(document,child.id),cell_left+margins.left,cell_width-margins.left-margins.right,fonts,options,issues,stop,depth+1,notes)) {
                    detail::CellUnit unit{story.id,child,height,nested.height};
                    unit.nested=std::make_shared<const TableRow>(nested);
                    unit.lines={flow.lines.size(),nested.lines.size()}; unit.cells={flow.cells.size(),nested.cells.size()}; unit.rows={flow.rows.size(),nested.rows.size()};
                    unit.row=nested.rows.front().row; flow.units.push_back(unit);
                    for(auto& row:nested.rows) { row.top+=height; flow.rows.push_back(row); }
                    for(auto& cell:nested.cells) { cell.top+=height; flow.cells.push_back(cell); }
                    for(auto& line:nested.lines) { shift_line(line,height); flow.lines.push_back(std::move(line)); }
                    height+=nested.height;
                }
                continue;
            }
            const auto& paragraph=find_paragraph(document,child.id);
            if(paragraph.style.layout.page_break_before) throw std::invalid_argument("Page breaks inside a table cell are not supported yet");
            height+=spacing[index].before;
            if(story.text_direction==CellTextDirection::horizontal) {
                for(auto& line:paragraph_lines(paragraph,fonts,options,cell_left+margins.left,cell_width-margins.left-margins.right,issues,stop,&story.cell_options,notes)) {
                    line.story=story.id; line.top=height; line.baseline+=height;
                    detail::CellUnit unit{story.id,child,height,line.height}; unit.lines={flow.lines.size(),1}; unit.space_before=spacing[index].before; unit.space_after=spacing[index].after; flow.units.push_back(unit);
                    height+=line.height; flow.lines.push_back(std::move(line));
                }
            } else {
                // Auto/minimum vertical text uses its intrinsic advance, bounded
                // by a page. An all-exact span instead wraps within authored height.
                const double inline_extent=cell_inline_extent(document,table,a,story,paragraph,cell_width,fonts,options,stop,notes);
                auto lines=paragraph_lines(paragraph,fonts,options,cell_left+margins.left,inline_extent,issues,stop,&story.cell_options,notes);
                double across=0; for(const auto& line:lines) across+=line.height;
                const double origin=height;
                for(auto& line:lines) {
                    const auto h=line.height; line.story=story.id; line.top=height; line.baseline+=height;
                    line.rotation={story.text_direction,cell_left+margins.left,origin,inline_extent,std::min(across,cell_width-margins.left-margins.right)};
                    flow.lines.push_back(std::move(line)); height+=h;
                }
                height=origin+inline_extent;
                if(across>cell_width-margins.left-margins.right+.001) issues.push_back({LayoutIssueKind::horizontal_overflow,{paragraph.id,0}});
            }
            height+=spacing[index].after;
        }
        flow.height=height+margins.bottom;
        if(a.rows==1 && table_row_height(table,a.row).rule!=RowHeightRule::exact) heights[a.row]=std::max(heights[a.row],flow.height);
    }
    // Row-spanning content constrains the sum of its rows. Height only increases,
    // so satisfying a later constraint cannot invalidate an earlier one.
    for(std::size_t i=0;i<spans.size();++i) if(spans[i].rows>1) {
        const auto& a=spans[i]; double occupied=0;
        for(auto r=a.row;r<a.row+a.rows;++r) occupied+=heights[r];
        std::size_t flexible=0;
        for(auto r=a.row;r<a.row+a.rows;++r) if(table_row_height(table,r).rule!=RowHeightRule::exact) ++flexible;
        const auto extra=flexible ? std::max(0.,content[i].height-occupied)/flexible : 0;
        for(auto r=a.row;r<a.row+a.rows;++r) if(table_row_height(table,r).rule!=RowHeightRule::exact) heights[r]+=extra;
    }
    std::vector<double> y(table.rows+1,0);
    for(std::size_t r=0;r<table.rows;++r) y[r+1]=y[r]+heights[r];
    // A taller peer or span can enlarge the row after rotated text was measured.
    // Reflow direct top-aligned paragraphs in that final frame, not the earlier
    // intrinsic estimate. Nested grids and physical center/bottom retain their flow.
    for(std::size_t i=0;i<spans.size();++i) {
        check_cancel(stop);
        const auto& a=spans[i]; const auto& story=find_story(document,table.cells[i]);
        auto& flow=content[i]; const auto final_height=y[a.row+a.rows]-y[a.row];
        if(story.text_direction==CellTextDirection::horizontal || story.vertical_alignment!=CellVerticalAlignment::top ||
            final_height<=flow.height+.001 || std::any_of(story.blocks.begin(),story.blocks.end(),[](const auto& block) { return block.kind==BlockKind::table; })) continue;
        const auto margins=cell_margins(table,story);
        const double inline_extent=std::max(1.,final_height-margins.top-margins.bottom);
        // Provisional wrapping can overflow even though the resolved frame fits.
        // Re-evaluate only this story's direct text; nested/peer issues stay intact.
        std::erase_if(issues,[&](const auto& issue) {
            return issue.kind==LayoutIssueKind::horizontal_overflow && std::any_of(story.blocks.begin(),story.blocks.end(),
                [&](const auto& block) { return block.id==issue.at.paragraph; });
        });
        rotated_paragraphs(document,story,flow,inline_extent,fonts,options,issues,stop,notes);
    }
    std::vector<TableRow> rows;
    for(std::size_t start=0;start<table.rows;) {
        auto end=start+1;
        // Connected vertical spans form one indivisible page band in this profile.
        for(;;) { const auto old=end; for(const auto& a:spans) if(a.row<end && a.row+a.rows>start) end=std::max(end,a.row+a.rows); if(end==old) break; }
        TableRow group; group.height=y[end]-y[start];
        for(auto r=start;r<end;++r) group.rows.push_back({table.id,r,left,y[r]-y[start],extent,heights[r]});
        for(std::size_t i=0;i<spans.size();++i) if(spans[i].row>=start && spans[i].row<end) {
            const auto& a=spans[i]; auto& flow=content[i]; const auto offset=y[a.row]-y[start];
            flow.cells[0].height=y[a.row+a.rows]-y[a.row];
            // Align one complete measured flow, including nested rectangles.
            // The outer cell/borders and row heights stay fixed for hit/selection.
            const auto alignment=find_story(document,table.cells[i]).vertical_alignment;
            if(flow.height>flow.cells[0].height+.001 && !flow.lines.empty())
                issues.push_back({LayoutIssueKind::vertical_overflow,{flow.lines.front().paragraph,flow.lines.front().first}});
            const double free_space=std::max(0.,flow.cells[0].height-flow.height);
            const double shift=alignment==CellVerticalAlignment::center ? free_space/2 : alignment==CellVerticalAlignment::bottom ? free_space : 0;
            for(auto unit:flow.units) {
                unit.top+=offset+shift;
                unit.lines.first+=group.lines.size(); unit.cells.first+=group.cells.size(); unit.rows.first+=group.rows.size(); group.units.push_back(unit);
            }
            for(auto& row:flow.rows) { row.top+=offset+shift; group.rows.push_back(row); }
            for(std::size_t nested=1;nested<flow.cells.size();++nested) flow.cells[nested].top+=shift;
            for(auto& line:flow.lines) { shift_line(line,shift); }
            for(auto& cell:flow.cells) { cell.top+=offset; group.cells.push_back(cell); }
            for(auto& line:flow.lines) { shift_line(line,offset); group.lines.push_back(std::move(line)); }
        }
        rows.push_back(std::move(group)); start=end;
    }
    return rows;
}

}

// Canonical quarter-turns preserve exact glyph resources and logical byte offsets.
LayoutPoint line_point(const LineBox& line,double x,double y) {
    const auto& r=line.rotation;
    if(r.direction==CellTextDirection::clockwise) return {r.x+r.height-(y-r.y),r.y+(x-r.x)};
    if(r.direction==CellTextDirection::counterclockwise) return {r.x+(y-r.y),r.y+r.width-(x-r.x)};
    return {x,y};
}
LayoutPoint inverse_line_point(const LineBox& line,double x,double y) {
    const auto& r=line.rotation;
    if(r.direction==CellTextDirection::clockwise) return {r.x+y-r.y,r.y+r.x+r.height-x};
    if(r.direction==CellTextDirection::counterclockwise) return {r.x+r.y+r.width-y,r.y+x-r.x};
    return {x,y};
}
LayoutRectangle line_rectangle(const LineBox& line,double x,double y,double width,double height) {
    const auto a=line_point(line,x,y),b=line_point(line,x+width,y+height);
    return {std::min(a.x,b.x),std::min(a.y,b.y),std::abs(a.x-b.x),std::abs(a.y-b.y)};
}
LayoutRectangle line_bounds(const LineBox& line) {
    auto box=line_rectangle(line,line.left,line.top,std::max(1.,line.width),line.height);
    for(const auto& image:line.images) if(image.rotation) {
        const auto angle=image.rotation*3.14159265358979323846/10800000.;
        const auto width=std::abs(std::cos(angle))*image.width+std::abs(std::sin(angle))*image.height;
        const auto height=std::abs(std::sin(angle))*image.width+std::abs(std::cos(angle))*image.height;
        const auto left=image.x+(image.width-width)/2,top=line.baseline-(image.height+height)/2;
        const auto right=std::max(box.x+box.width,left+width),bottom=std::max(box.y+box.height,top+height);
        box.x=std::min(box.x,left);box.y=std::min(box.y,top);box.width=right-box.x;box.height=bottom-box.y;
    }
    if(line.horizontal_clip) {
        const auto left=std::clamp(box.x,line.horizontal_clip->left,line.horizontal_clip->right);
        const auto right=std::clamp(box.x+box.width,left,line.horizontal_clip->right); box.x=left; box.width=right-left;
    }
    return box;
}
LayoutRectangle caret_rectangle(const LineBox& line,std::size_t stop) {
    const auto marker_height=line.height>0 || line.runs.empty() ? std::max(1.,line.height) : std::max(1.,line.runs.front().shaped.ascender-line.runs.front().shaped.descender);
    auto box=line_rectangle(line,line.carets.at(stop).x,line.top,0,marker_height);
    if(line.horizontal_clip) {
        const auto left=std::clamp(box.x,line.horizontal_clip->left,line.horizontal_clip->right);
        const auto right=std::clamp(box.x+box.width,left,line.horizontal_clip->right); box.x=left; box.width=right-left;
    }
    if(line.vertical_clip) {
        if(box.y<line.vertical_clip->top || box.y>line.vertical_clip->bottom) box.width=0;
        const auto top=std::clamp(box.y,line.vertical_clip->top,line.vertical_clip->bottom);
        const auto bottom=std::clamp(box.y+box.height,top,line.vertical_clip->bottom);
        box.y=top; box.height=bottom-top;
    }
    return box;
}
// Intersect without placing empty geometry beyond an ancestor's visible edge.
static VerticalClip intersect_vertical(VerticalClip box,VerticalClip clip) {
    const auto top=std::clamp(box.top,clip.top,clip.bottom);
    return {top,std::clamp(box.bottom,top,clip.bottom)};
}
VerticalClip visible_vertical_bounds(const LineBox& line) {
    const auto physical=line_bounds(line); const VerticalClip box{physical.y,physical.y+physical.height};
    return line.vertical_clip ? intersect_vertical(box,*line.vertical_clip) : box;
}
VerticalClip visible_vertical_bounds(const LayoutCell& cell) {
    return cell.vertical_clip.value_or(VerticalClip{cell.top,cell.top+cell.height});
}
// Compute ancestor clipping once per completed layout, not on every paint/hit.
// Own semantic rectangles and all text remain available for edits and history.
static void clip_table_geometry(LayoutResult& result) {
    std::unordered_map<ObjectId,StoryId> parent;
    for(const auto& story:result.document->stories) for(const auto& block:story.blocks)
        if(block.kind==BlockKind::table) parent.emplace(block.id,story.id);
    for(auto& page:result.pages) {
        std::unordered_map<StoryId,VerticalClip> visible;
        for(auto& cell:page.cells) {
            const VerticalClip box{cell.top,cell.top+cell.height};
            auto bounds=box;
            const auto owner=parent.find(cell.table);
            if(owner!=parent.end()) if(const auto outer=visible.find(owner->second);outer!=visible.end()) bounds=intersect_vertical(box,outer->second);
            if(bounds!=box) cell.vertical_clip=bounds;
            visible.emplace(cell.story,bounds);
        }
        for(auto& row:page.rows) {
            const auto owner=parent.find(row.table);
            if(owner!=parent.end()) if(const auto outer=visible.find(owner->second);outer!=visible.end()) {
                const VerticalClip box{row.top,row.top+row.height}; const auto bounds=intersect_vertical(box,outer->second);
                if(bounds!=box) row.vertical_clip=bounds;
            }
        }
        for(auto& line:page.lines) if(find_story(*result.document,line.story).kind==StoryKind::table_cell) {
            line.vertical_clip=visible.at(line.story);
            if(line.rotation.direction!=CellTextDirection::horizontal || !find_story(*result.document,line.story).cell_options.wrap_text) {
                const auto cell=std::find_if(page.cells.begin(),page.cells.end(),[&](const auto& value) { return value.story==line.story; });
                line.horizontal_clip=HorizontalClip{cell->left,cell->left+cell->width};
            }
        }
    }
}

// Paint properties are resolved once on canonical geometry, independent of UI
// themes. Shared grid segments have one author, including merged-cell contacts.
static void style_table_geometry(LayoutResult& result) {
    for(auto& page:result.pages) {
        std::map<ObjectId,std::vector<const LayoutRow*>> tables;
        for(const auto& row:page.rows) tables[row.table].push_back(&row);
        for(const auto& [id,rows]:tables) {
            const auto& table=find_table(*result.document,id); const auto& props=table.properties;
            const std::uint32_t accent=props.style==TableStyle::blue ? 0xd9e8fb : props.style==TableStyle::green ? 0xdaf0df : 0xdedede;
            const std::uint32_t band=props.style==TableStyle::blue ? 0xeef5fc : props.style==TableStyle::green ? 0xf1f8f2 : 0xf4f4f4;
            for(auto& cell:page.cells) if(cell.table==id) {
                cell.shading=find_story(*result.document,cell.story).shading;
                if(cell.shading.background==automatic_color && props.style!=TableStyle::grid && props.style!=TableStyle::plain) {
                    const bool emphasized=(props.header_row && cell.row<std::max<std::size_t>(1,table.header_rows)) || (props.total_row && cell.row+cell.rows==table.rows) ||
                        (props.first_column && cell.column==0) || (props.last_column && cell.column+cell.columns==table.columns);
                    if(emphasized) cell.shading.background=accent;
                    else if((props.banded_rows && cell.row%2) || (props.banded_columns && cell.column%2)) cell.shading.background=band;
                }
            }
            using Key=std::tuple<bool,std::size_t,std::size_t>; std::map<Key,CellBorder> overrides;
            for(const auto& edge:table.borders) overrides.emplace(Key{edge.horizontal,edge.row,edge.column},edge.style);
            std::vector<StoryId> owner(table.rows*table.columns);
            const auto extents=table_cell_extents(table);
            for(std::size_t n=0;n<table.cells.size();++n) {
                const auto& a=extents[n]; for(auto r=a.row;r<a.row+a.rows;++r) for(auto c=a.column;c<a.column+a.columns;++c) owner[r*table.columns+c]=table.cells[n];
            }
            CellBorder fallback; if(props.style==TableStyle::plain) fallback={BorderLine::none,0,automatic_color};
            if(props.style==TableStyle::blue) fallback.color=0x9cb8d8;
            if(props.style==TableStyle::gray) fallback.color=0xa0a0a0;
            if(props.style==TableStyle::green) fallback.color=0x99b9a2;
            std::map<double,std::vector<double>> widths_by_extent;
            for(const auto* row:rows) {
                auto [widths,created]=widths_by_extent.try_emplace(row->width);
                if(created) widths->second=table_column_widths(*result.document,id,row->width);
                std::vector<double> x(table.columns+1,row->left);
                for(std::size_t c=0;c<table.columns;++c) x[c+1]=x[c]+widths->second[c];
                if(props.right_to_left) for(auto& value:x) value=row->left+row->width-(value-row->left);
                auto emit=[&](bool horizontal,std::size_t r,std::size_t c,double x1,double y1,double x2,double y2) {
                    const auto found=overrides.find(Key{horizontal,r,c}); const auto style=found==overrides.end() ? fallback : found->second;
                    if(style.line!=BorderLine::none) page.borders.push_back({x1,y1,x2,y2,style,row->vertical_clip});
                };
                const auto r=row->row;
                const bool first_on_page=std::none_of(rows.begin(),rows.end(),[&](const auto* prior) { return prior->row+1==r; });
                const bool last_on_page=std::none_of(rows.begin(),rows.end(),[&](const auto* next) { return next->row==r+1; });
                const bool header_join=std::any_of(rows.begin(),rows.end(),[&](const auto* prior) { return prior->repeated && prior->row+1!=r && std::abs(prior->top+prior->height-row->top)<.001; });
                for(std::size_t c=0;c<table.columns;++c) {
                    if(!header_join && (first_on_page || !r || owner[(r-1)*table.columns+c]!=owner[r*table.columns+c])) emit(true,r,c,x[c],row->top,x[c+1],row->top);
                    if(last_on_page) emit(true,r+1,c,x[c],row->top+row->height,x[c+1],row->top+row->height);
                }
                for(std::size_t c=0;c<=table.columns;++c)
                    if(!c || c==table.columns || owner[r*table.columns+c-1]!=owner[r*table.columns+c]) emit(false,r,c,x[c],row->top,x[c],row->top+row->height);
            }
        }
    }
}

// Public geometry-only query shares the same structural constraints as layout.
std::vector<double> table_column_minimums(const DocumentState& state,ObjectId id) {
    return column_minimums(state,find_table(state,id),0);
}

// Resolve unit-column geometry even when no individual unit cell is visible.
std::vector<double> table_column_widths(const DocumentState& state,ObjectId id,double available) {
    if(!std::isfinite(available) || available<=0) throw std::invalid_argument("Invalid table extent");
    return column_widths(state,find_table(state,id),available,0);
}

// Logical rows are emitted once, independently of cell spanning/storage order.
std::vector<double> table_row_heights(const LayoutResult& layout,ObjectId id) {
    const auto& table=find_table(*layout.document,id); std::vector<double> result(table.rows,-1);
    for(const auto& page:layout.pages) for(const auto& row:page.rows) if(row.table==id && !row.repeated) result.at(row.row)=row.source_height ? row.source_height : row.height;
    if(std::any_of(result.begin(),result.end(),[](double value) { return value<0; })) throw std::invalid_argument("Layout has incomplete table rows");
    return result;
}

// Ideal widths use canonical shaping without wrapping; spanning requirements are
// apportioned over their logical columns. Recursion retains nested minima.
std::vector<Twips> table_content_widths(const DocumentState& state,ObjectId id,double available,const std::vector<FontBinding>& fonts,const LayoutOptions& options) {
    std::optional<detail::NoteFlow> flow;
    if(std::any_of(state.objects.begin(),state.objects.end(),[](const auto& o) {return o.inline_reference;})) flow.emplace(state);
    const auto* notes=flow ? &*flow : nullptr;
    const auto& table=find_table(state,id); auto desired=column_minimums(state,table,0); const auto extents=table_cell_extents(table);
    const auto current=column_widths(state,table,available,0);
    std::unordered_map<StoryId,double> rotated_widths;
    for(auto owner:table.cells) {
        const auto& story=find_story(state,owner);
        if(story.text_direction!=CellTextDirection::horizontal && story.vertical_alignment==CellVerticalAlignment::top &&
            std::none_of(story.blocks.begin(),story.blocks.end(),[](const auto& block) { return block.kind==BlockKind::table; })) rotated_widths.emplace(owner,0);
    }
    // Auto-fit consumes the same resolved rotated columns as visible layout.
    // No second provisional height estimate may restore the old wrapping.
    if(!rotated_widths.empty()) {
        std::vector<LayoutIssue> issues;
        for(const auto& row:table_rows(state,table,0,available,fonts,options,issues,{},0,notes))
            for(const auto& line:row.lines) if(auto at=rotated_widths.find(line.story);at!=rotated_widths.end()) at->second+=line.height;
        for(auto& [owner,across]:rotated_widths)
            for(const auto& spacing:detail::paragraph_spacings(state,find_story(state,owner))) across+=spacing.before+spacing.after;
    }
    for(std::size_t n=0;n<table.cells.size();++n) {
        const auto& story=find_story(state,table.cells[n]); const auto m=cell_margins(table,story); double content=1;
        const auto rotated=rotated_widths.find(story.id);
        if(rotated!=rotated_widths.end()) content=std::max(content,rotated->second);
        for(const auto& block:story.blocks) {
            if(block.kind==BlockKind::table) {
                const auto child=table_content_widths(state,block.id,available-m.left-m.right,fonts,options);
                content=std::max(content,std::accumulate(child.begin(),child.end(),0.));
            } else {
                const auto& p=find_paragraph(state,block.id); std::vector<LayoutIssue> issues;
                if(story.text_direction==CellTextDirection::horizontal) {
                    for(const auto& line:paragraph_lines(p,fonts,options,0,1e9,issues,{},nullptr,notes)) content=std::max(content,line.width+p.style.layout.left_indent+p.style.layout.right_indent+std::max<Twips>(0,p.style.layout.first_line_indent));
                } else if(rotated==rotated_widths.end()) {
                    const auto& a=extents[n];
                    const auto width=std::accumulate(current.begin()+a.column,current.begin()+a.column+a.columns,0.);
                    const auto inline_extent=cell_inline_extent(state,table,a,story,p,width,fonts,options,{},notes);
                    double across=0; for(const auto& line:paragraph_lines(p,fonts,options,0,inline_extent,issues,{},nullptr,notes)) across+=line.height;
                    content=std::max(content,across);
                }
            }
        }
        const auto& a=extents[n]; const double share=(content+m.left+m.right)/a.columns;
        for(auto c=a.column;c<a.column+a.columns;++c) desired[c]=std::max(desired[c],share);
    }
    auto candidate=table; candidate.column_widths.clear(); candidate.properties.relative_width=0;
    for(auto width:desired) candidate.column_widths.push_back(static_cast<Twips>(std::min(1e9,std::ceil(width))));
    const auto fitted=column_widths(state,candidate,available,0); std::vector<Twips> result;
    for(auto width:fitted) result.push_back(static_cast<Twips>(std::ceil(width)));
    return result;
}

// Word's keep-with-next in every terminating cell links successive table rows.
// A complete row chain behaves like keep-table when it fits a fresh page; source
// paragraph flags remain canonical, so editing/export never invents a table flag.
bool row_keep_chain(const DocumentState& state,const Table& table) {
    if(table.rows<2) return false;
    std::vector<bool> linked(table.rows-1,true);
    for(const auto& cell:table_cell_extents(table)) {
        const auto boundary=cell.row+cell.rows-1;if(boundary+1>=table.rows) continue;
        const auto& story=find_story(state,table_cell_at(table,cell.row,cell.column));
        if(story.blocks.empty() || story.blocks.back().kind!=BlockKind::paragraph || !find_paragraph(state,story.blocks.back().id).style.layout.keep_with_next) linked[boundary]=false;
    }
    return std::all_of(linked.begin(),linked.end(),[](bool value) {return value;});
}

// Checkpoints cover only the ordinary flow whose state is fully represented
// by page/y and emitted geometry counts. Rich dependencies keep full pagination.
static bool ordinary_flow(const DocumentState& state) {
    for(const auto& table:state.tables) if(table.properties.placement) return false;
    if(!state.fields.empty() || !state.lists.empty() || state.mirror_margins || state.page.columns.count!=1 || state.header || state.different_first_header) return false;
    if(state.final_section) {
        const auto& section=*state.final_section;
        if(section.page!=state.page || section.header || section.first_header || section.even_header || section.footer || section.first_footer || section.even_footer || section.page_start) return false;
    }
    for(const auto& object:state.objects) if(object.kind!=AnchoredKind::image || !object.inline_reference) return false;
    for(const auto& paragraph:state.paragraphs) if(paragraph->section_end) return false;
    return true;
}
struct FlowRestart {
    const LayoutResult& before;
    std::size_t begin,changed;
};

// Shared full layout retains canonical line/cell boxes; incremental caches follow later.
static LayoutResult layout_pass(Snapshot document, const std::vector<FontBinding>& fonts, const LayoutOptions& options, std::stop_token stop,const std::unordered_map<FieldId,std::string>& values,std::optional<detail::ColumnBalance> balance,const detail::FramePages& frame_pages,detail::ParagraphCache* cache,const FlowRestart* restart=nullptr) {
    check_cancel(stop);
    if (!document) throw std::invalid_argument("Layout requires a snapshot");
    if(!restart) {validate_structure(*document);validate_page(document->page);}

    std::optional<detail::NoteFlow> note_flow;
    if(restart) {
        note_flow.emplace(*document,restart->before.flow->pictures);
        note_flow->retained_cache=restart->before.flow->measurements.get();
    }
    else if(cache || !document->objects.empty() || !document->fields.empty() || !document->lists.empty()) {note_flow.emplace(*document);note_flow->cache=cache;note_flow->bookmark_fields=values;note_flow->field_context(1,1);}
    const auto* notes=note_flow ? &*note_flow : nullptr;
    if(!restart) {
    if (options.default_tab <= 0 || options.language.empty() || options.language.find('\0') != std::string::npos)
        throw std::invalid_argument("Invalid layout language/default tab");
    if (options.direction != BaseDirection::automatic && options.direction != BaseDirection::left_to_right && options.direction != BaseDirection::right_to_left)
        throw std::invalid_argument("Invalid base direction");
    for (std::size_t i = 0; i < fonts.size(); ++i) {
        if (fonts[i].family.empty() || fonts[i].faces.empty()) throw std::invalid_argument("Empty font binding");
        for (std::size_t j = 0; j < i; ++j)
            if (fonts[i].family == fonts[j].family && fonts[i].bold == fonts[j].bold && fonts[i].italic == fonts[j].italic)
                throw std::invalid_argument("Ambiguous font binding");
    }
    }
    LayoutResult result{document, options, std::string("basic-flow-v1; HB ") + hb_version_string() +
        "; bidi " FRIBIDI_VERSION "/UCD " FRIBIDI_UNICODE_VERSION "; linebreak 8.0.1/UCD 17; graphemes " + unicode_version(), {{}}, {}};
    std::shared_ptr<detail::LayoutFlow> trace;
    if(restart) trace=std::make_shared<detail::LayoutFlow>(*restart->before.flow);
    else if(ordinary_flow(*document)) trace=std::make_shared<detail::LayoutFlow>();
    const auto& page = document->page;
    if(restart) result.profile=restart->before.profile;
    else if(std::any_of(document->paragraphs.begin(),document->paragraphs.end(),[](const auto& p) { return p->style.layout.line_spacing!=LineSpacing{}; }))
        result.profile+="; line-spacing-v1";
    double physical_bottom=static_cast<double>(page.height)-page.margin_bottom;
    double bottom=physical_bottom;
    double body_top=page.margin_top;
    double y = body_top;
    const auto& columns=page.columns;
    if(columns.count>1 && (document->stories.size()!=1 || !document->objects.empty() || !document->fields.empty() ||
       std::any_of(document->paragraphs.begin(),document->paragraphs.end(),[](const auto& p) {return p->section_end.has_value();})))
        throw std::invalid_argument("Text columns currently require one paragraph body without secondary stories, objects or fields");
    const double usable = (double(page.width)-page.margin_left-page.margin_right-(columns.count-1)*double(columns.gap))/columns.count;
    std::size_t column=0,area_first_line=0;
    if(!restart) {
    if(std::any_of(document->tables.begin(),document->tables.end(),[](const auto& t) { return !t.spans.empty(); })) result.profile+="; spanning-cells-v1";
    if(std::any_of(document->tables.begin(),document->tables.end(),[](const auto& t) { return std::any_of(t.row_heights.begin(),t.row_heights.end(),[](const auto& h) { return h.allow_split; }); }))
        result.profile += "; simple-cell-row-continuations-v1";
    if (!document->tables.empty()) result.profile += "; equal-column-tables-v1";
    if(std::any_of(document->tables.begin(),document->tables.end(),[](const auto& t) { return !t.column_widths.empty(); }))
        result.profile += "; preferred-table-columns-v1";
    if (std::any_of(document->paragraphs.begin(), document->paragraphs.end(), [](const auto& p) { return !p->characters.empty(); }))
        result.profile += "; character-spans-v1";
    for (const auto& story : document->stories)
        if (story.kind == StoryKind::table_cell && std::any_of(story.blocks.begin(), story.blocks.end(), [](const auto& block) { return block.kind == BlockKind::table; })) {
            result.profile += "; nested-cell-tables-v1"; break;
        }
    }
    std::optional<detail::FootnoteFlow> footnotes;
    auto header_lines=[&](StoryId owner,std::vector<LineBox>& output) {
        return detail::header_story_lines(*document,owner,output,fonts,options,result.issues,stop,notes);
    };
    double default_top=body_top,first_top=body_top;
    if(document->header!=body_story || document->different_first_header) {
        std::vector<LineBox> measured_header;
        if(document->header!=body_story) default_top=std::max(default_top,header_lines(document->header,measured_header));
        first_top=default_top;
        if(document->different_first_header) first_top=document->first_header==body_story ? double(page.margin_top) : std::max(double(page.margin_top),header_lines(document->first_header,measured_header));
        body_top=first_top;y=body_top;
        if(std::max(first_top,default_top)>=physical_bottom) throw std::invalid_argument("Header leaves no usable page body");
        result.profile+="; first-default-headers-v2";
    }
    if(notes && !notes->footnotes.empty()) {
        footnotes.emplace(*notes,footnote_texts(*notes,fonts,options,result.issues,stop,page.margin_left,usable),stop,body_top);
        result.profile+="; managed-footnotes-v1";
    }
    auto occupied = [&] { return !result.pages.back().cells.empty() || std::any_of(result.pages.back().lines.begin()+area_first_line,result.pages.back().lines.end(),[](const auto& line) {return line.height>0;}); };
    constexpr double note_gap=240;
    bool note_phase=false;
    std::vector<std::pair<std::size_t,double>> separators;
    auto reserve_separator=[&] {separators.emplace_back(result.pages.size()-1,y+note_gap/2);y+=note_gap;};
    std::unordered_map<ObjectId,detail::FloatingPlacement> float_positions;
    std::vector<std::pair<std::size_t,LayoutRectangle>> exclusions;
    // Measure real table bands once, then use their natural rectangle both for
    // body exclusions and final cell/line placement on the resolved anchor page.
    struct FloatingTable {ObjectId id;std::size_t page;double top;std::vector<TableRow> rows;};
    std::vector<FloatingTable> floating_tables;
    for(const auto& source:document->tables) if(source.properties.placement) {
        if(columns.count!=1 || footnotes || document->mirror_margins ||
           std::any_of(document->paragraphs.begin(),document->paragraphs.end(),[](const auto& p) {return p->section_end.has_value();}) ||
           (document->final_section && document->final_section->page!=page))
            throw std::invalid_argument("Floating tables currently require a single-column body without footnotes or section page changes");
        auto table=source;table.properties.alignment=TableAlignment::left;table.properties.left_indent=0;
        const auto& p=*source.properties.placement;
        auto rows=table_rows(*document,table,page.margin_left+p.x,usable,fonts,options,result.issues,stop,0,notes);
        double height=0,width=0;for(const auto& row:rows) {height+=row.height;for(const auto& cell:row.cells) width=std::max(width,cell.left+cell.width-page.margin_left-p.x);}
        const double top=page.margin_top+p.y;
        if(p.x+width>usable+.001 || top<body_top || top+height>physical_bottom+.001)
            throw std::invalid_argument("Floating table must fit within one page's body margins");
        const auto n=frame_pages.contains(source.id) ? frame_pages.at(source.id) : 0;
        const LayoutRectangle box{double(page.margin_left+p.x-p.distance_left),top-p.distance_top,width+p.distance_left+p.distance_right,height+p.distance_top+p.distance_bottom};
        for(const auto& prior:floating_tables) if(prior.page==n) {
            const auto& other=*find_table(*document,prior.id).properties.placement;
            double other_height=0;for(const auto& row:prior.rows) other_height+=row.height;
            const auto left=prior.rows.front().rows.front().left;
            const auto right=left+prior.rows.front().rows.front().width;
            if(box.x<right+other.distance_right && box.x+box.width>left-other.distance_left && box.y<prior.top+other_height+other.distance_bottom && box.y+box.height>prior.top-other.distance_top)
                throw std::invalid_argument("Overlapping floating tables require a later layout profile");
        }
        exclusions.push_back({n,box});floating_tables.push_back({source.id,n,top,std::move(rows)});
    }
    for(const auto& object:document->objects) if(object.geometry.relative_to_margin && frame_pages.contains(object.id)) {
        const auto n=frame_pages.at(object.id);float_positions.emplace(object.id,detail::FloatingPlacement{n,0});
        if(object.geometry.wrap==Wrap::square) {
            const auto& g=object.geometry;const auto origin=detail::frame_origin(g,page,0);
            if(g.x-g.wrap_left>=720 && usable-g.x-g.width-g.wrap_right>=720)
                throw std::invalid_argument("Margin frames with two usable wrapping sides require a later profile");
            exclusions.push_back({n,{origin.x-g.wrap_left,origin.y-g.wrap_top,double(g.width+g.wrap_left+g.wrap_right),double(g.height+g.wrap_top+g.wrap_bottom)}});
        }
    }
    std::vector<const SectionProperties*> page_sections(1,nullptr);
    const SectionProperties* active_section=nullptr;
    double body_height=bottom-body_top;
    // A continuous boundary changes the next page's format. Existing ink and
    // its header remain owned by the section that began the physical page.
    auto configure_page=[&](bool first) {
        if(!active_section) {body_top=result.pages.size()==1 ? first_top : default_top;physical_bottom=double(page.height)-page.margin_bottom;}
        else {
            const auto& section=*active_section;auto header=section.header;
            const bool section_headers=section.header || section.first_header || section.even_header;
            if(section.even_and_odd && result.pages.size()%2==0) header=section.even_header;
            if(first && section.different_first_page) header=section.first_header;
            if(!section_headers) header=result.pages.size()==1 && document->different_first_header ? document->first_header : document->header;
            std::vector<LineBox> measured_header;
            body_top=section.page.margin_top;
            if(header!=body_story) body_top=std::max(body_top,detail::header_story_lines(*document,header,measured_header,fonts,options,result.issues,stop,notes,section_headers ? &section : nullptr));
            physical_bottom=double(page.height)-section.page.margin_bottom;
            if(body_top>=physical_bottom) throw std::invalid_argument("Section header leaves no usable page body");
        }
        if(balance && balance->page==result.pages.size()-1) physical_bottom=std::min(physical_bottom,body_top+balance->height);
    };
    auto next_page = [&](bool physical=false) {
        if(!physical && column+1<columns.count) {
            ++column;area_first_line=result.pages.back().lines.size();y=body_top;bottom=physical_bottom;return;
        }
        column=0;area_first_line=0;
        if(footnotes) footnotes->finish(result.pages.back(),y);
        result.pages.push_back({});page_sections.push_back(active_section);configure_page(page_sections.size()<2 || page_sections[page_sections.size()-2]!=active_section);y=body_top;bottom=physical_bottom;
        body_height=bottom-body_top-(note_phase ? note_gap : 0);
        if(footnotes) footnotes->begin_page(body_top);
        if(note_phase) reserve_separator();
    };
    const auto& blocks = notes && !restart ? notes->blocks : find_story(*document, body_story).blocks;
    std::vector<const SectionProperties*> block_sections(blocks.size(),nullptr);
    if(!restart) {
    std::size_t section_begin=0;
    for(std::size_t i=0;i<blocks.size();++i) if(blocks[i].kind==BlockKind::paragraph) {
        const auto& paragraph=find_paragraph(*document,blocks[i].id);
        if(!paragraph.section_end) continue;
        for(auto j=section_begin;j<=i;++j) block_sections[j]=&*paragraph.section_end;
        section_begin=i+1;
    }
    if(document->final_section) for(auto j=section_begin;j<blocks.size();++j) block_sections[j]=&*document->final_section;
    for(auto section:block_sections) if(section) {
        const auto& setup=section->page;
        if(setup.columns!=columns && (setup.columns.count>1 || columns.count>1))
            throw std::invalid_argument("Changing text columns between sections requires a later profile");
        if((setup.margin_top!=page.margin_top || setup.margin_bottom!=page.margin_bottom) &&
           std::any_of(document->objects.begin(),document->objects.end(),[](const auto& o) {return o.geometry.relative_to_margin;}))
            throw std::invalid_argument("Margin frames with changing section vertical margins require a later profile");
        if(setup.width!=page.width || setup.height!=page.height || setup.margin_left!=page.margin_left || setup.margin_right!=page.margin_right)
            throw std::invalid_argument("Mixed section paper sizes or horizontal margins require a later profile");
        if(footnotes && (setup.margin_top!=page.margin_top || setup.margin_bottom!=page.margin_bottom))
            throw std::invalid_argument("Section-local footnote reservation requires a later profile");
    }
    }
    active_section=blocks.empty() ? nullptr : block_sections.front();page_sections.front()=active_section;
    configure_page(true);y=body_top;bottom=physical_bottom;body_height=bottom-body_top;
    // next_page is shared by ordinary wrapping, tables and explicit source breaks.

    if(notes && notes->blocks.size()>notes->body_blocks) result.profile+="; managed-endnotes-v1";
    // Measure look-ahead paragraphs/rows once. Retire each cache entry after
    // placement; all output still uses the original shaped line/caret boxes.
    std::vector<std::vector<LineBox>> measured(blocks.size());
    std::vector<std::vector<TableRow>> measured_tables(blocks.size());
    auto paragraph_at = [&](std::size_t index) -> const Paragraph& { return find_paragraph(*document, blocks[index].id); };
    auto measure = [&](std::size_t index) -> const std::vector<LineBox>& {
        if (measured[index].empty()) measured[index] = paragraph_lines(paragraph_at(index), fonts, options, page.margin_left, usable, result.issues, stop,nullptr,notes);
        return measured[index];
    };
    auto rows_at = [&](std::size_t index) -> const std::vector<TableRow>& {
        if (measured_tables[index].empty()) measured_tables[index] = table_rows(*document, find_table(*document, blocks[index].id), page.margin_left, usable, fonts, options, result.issues, stop,0,notes);
        return measured_tables[index];
    };
    auto height = [](const std::vector<LineBox>& lines, std::size_t first, std::size_t last) {
        double value = 0;
        for (auto i = first; i < last; ++i) value += lines[i].height;
        return value;
    };
    // A chain ends at an explicit page break or table's first intact row. If a
    // whole chain cannot fit, reserve only its next paragraph's minimum fragment.
    const auto spacing=restart ? restart->before.flow->spacing : std::make_shared<const std::vector<detail::ParagraphSpacing>>(notes ? notes->spacing : detail::paragraph_spacings(*document,find_story(*document,body_story)));
    if(trace && !restart) {
        trace->picture_owner=document;if(notes) trace->pictures=notes->pictures;
        trace->spacing=spacing;trace->points.resize(blocks.size()+1);
    }
    if(restart) {
        const auto& point=trace->points[restart->begin];
        result.pages.assign(restart->before.pages.begin(),restart->before.pages.begin()+point.page+1);
        auto& current=result.pages.back();current.lines.resize(point.lines);current.cells.resize(point.cells);current.rows.resize(point.rows);current.borders.clear();
        page_sections.assign(result.pages.size(),nullptr);y=point.y;
    }
    auto checkpoint=[&] {const auto& output=result.pages.back();return detail::FlowPoint{result.pages.size()-1,output.lines.size(),output.cells.size(),output.rows.size(),y};};
    auto following = [&](std::size_t index, bool chain,std::vector<std::span<const LineBox>>* ranges=nullptr) {
        double need = 0;
        for (auto next = index + 1; next < blocks.size(); ++next) {
            check_cancel(stop);
            if((notes && !restart && notes->owners[next]!=notes->owners[index]) || block_sections[next]!=block_sections[index]) break;
            if (blocks[next].kind == BlockKind::table) {
                const auto& table=find_table(*document,blocks[next].id);
                if(table.properties.placement) continue;
                double whole=0; for(const auto& band:rows_at(next)) whole+=band.height;
                if((table.properties.keep_together || row_keep_chain(*document,table)) && whole<=body_height) {
                    if(ranges) for(const auto& band:rows_at(next)) ranges->push_back(band.lines);
                    need+=whole;break;
                }
                // Keep the preceding paragraph with the complete header prefix
                // and first data band, matching the table's own reservation.
                double header=0;
                for(const auto& band:rows_at(next)) {
                    if(band.rows.front().row>=table.header_rows) {
                        need+=footnotes && footnotes->references(band.lines) ? band.height : detail::row_start_height(*document,table,band,body_height-header,stop);
                        if(ranges) ranges->push_back(band.lines);break;
                    }
                    header+=band.height;need+=band.height;if(ranges) ranges->push_back(band.lines);
                }
                break;
            }
            const auto& layout = paragraph_at(next).style.layout;
            if (layout.page_break_before) break;
            const auto& lines = measure(next);
            const bool whole = layout.keep_lines || (chain && layout.keep_with_next);
            const auto count = whole ? lines.size() : std::min<std::size_t>(lines.size(), layout.widow_control ? 2 : 1);
            need += (*spacing)[next].before + height(lines, 0, count);
            if(ranges) ranges->push_back(std::span(lines).first(count));
            if (!chain || !layout.keep_with_next) break;
            need += (*spacing)[next].after;
            if (need > body_height) break;
        }
        return need;
    };
    std::size_t last_changed_page=restart ? result.pages.size()-1 : 0;
    bool converged=false;
    for (std::size_t index = restart ? restart->begin : 0; index < blocks.size(); ++index) {
        if(restart && index>restart->changed) {
            const auto prior=trace->points[index];const auto now=checkpoint();
            if(prior.page==now.page && prior.y==now.y) {
                // The rest has identical source and incoming physical flow.
                // Keep newly emitted prefix geometry and reuse the exact suffix.
                const auto& old=restart->before.pages[prior.page];auto& current=result.pages.back();
                current.lines.insert(current.lines.cend(),old.lines.begin()+prior.lines,old.lines.end());
                current.cells.insert(current.cells.cend(),old.cells.begin()+prior.cells,old.cells.end());
                current.rows.insert(current.rows.cend(),old.rows.begin()+prior.rows,old.rows.end());
                for(std::size_t n=index;n<trace->points.size() && trace->points[n].page==now.page;++n) {
                    auto& point=trace->points[n];point.lines=point.lines-prior.lines+now.lines;
                    point.cells=point.cells-prior.cells+now.cells;point.rows=point.rows-prior.rows+now.rows;
                }
                converged=true;last_changed_page=now.page;
                result.pages.insert(result.pages.end(),restart->before.pages.begin()+prior.page+1,restart->before.pages.end());
                break;
            }
        }
        if(restart && (index-restart->begin>=96)) throw LayoutCancelled{};
        if(trace) trace->points[index]=checkpoint();
        if(block_sections[index]!=active_section) {
            active_section=block_sections[index];
            if(active_section && active_section->start!=SectionProperties::Start::continuous) {
                if(occupied()) next_page(true);else {page_sections.back()=active_section;configure_page(true);y=body_top;bottom=physical_bottom;body_height=bottom-body_top;}
                const auto kind=active_section->start;
                if((kind==SectionProperties::Start::odd_page && result.pages.size()%2==0) ||
                   (kind==SectionProperties::Start::even_page && result.pages.size()%2!=0)) next_page(true);
            } else if(!occupied()) {page_sections.back()=active_section;configure_page(true);y=body_top;bottom=physical_bottom;body_height=bottom-body_top;}
        }

        const auto& block = blocks[index];
        check_cancel(stop);
        if (block.kind == BlockKind::table) {
            if(find_table(*document,block.id).properties.placement) continue;
            auto next_table_page=[&] {next_page();while(footnotes && footnotes->pending()) next_page();};
            if(footnotes && footnotes->spills()) next_table_page();
            (void)rows_at(index);
            const auto& table=find_table(*document,block.id);
            auto& rows=measured_tables[index]; std::vector<TableRow> headers; double header_height=0;
            // In-flow tables cannot flow beside a float. Reserve their full
            // vertical band before the existing row paginator places cells.
            double obstruction=0;for(const auto& row:rows) obstruction+=row.height;
            for(const auto& [n,box]:exclusions) if(n==result.pages.size()-1 && y<box.y+box.height && y+obstruction>box.y) y=box.y+box.height;
            double whole=0; for(const auto& row:rows) whole+=row.height;
            const bool keep_table=table.properties.keep_together || row_keep_chain(*document,table);
            if(keep_table && whole<=body_height && occupied() && y+whole>bottom) next_table_page();
            if(footnotes && keep_table && whole<=body_height) {
                for(;;) {
                    auto trial=footnotes->trial();bool fits=true;
                    for(const auto& row:rows) fits &= footnotes->add(trial,row.lines,y+whole,whole);
                    if(fits) {footnotes->accept(std::move(trial));bottom=footnotes->bottom();break;}
                    if(!occupied() && !footnotes->pending()) break; // Infeasible combined keep relaxes on a fresh page.
                    next_table_page();
                }
            }
            for(const auto& row:rows) if(!row.rows.empty() && row.rows.front().row<table.header_rows) { headers.push_back(row); header_height+=row.height; }
            // A header prefix is kept with the first data band. Never emit a page
            // containing only an orphan header, or retry a band that cannot fit.
            std::size_t header_bands=headers.size();
            const auto first_data=header_bands<rows.size() ? detail::row_start_height(*document,table,rows[header_bands],body_height-header_height,stop) : 0;
            if(table.header_rows && header_height+first_data>body_height+.001)
                throw std::invalid_argument("Header rows and the next row do not fit on a page");
            if(table.header_rows && occupied() && y+header_height+first_data>bottom+.001) next_table_page();
            if(footnotes && table.header_rows) {
                for(;;) {
                    auto trial=footnotes->trial();
                    const auto data=header_bands<rows.size() && footnotes->references(rows[header_bands].lines) ? rows[header_bands].height : first_data;
                    bool fits=true;
                    for(const auto& header:headers) fits &= footnotes->add(trial,header.lines,y+header_height+data,header_height+data);
                    if(header_bands<rows.size()) fits &= footnotes->add(trial,rows[header_bands].lines,y+header_height+data,header_height+data);
                    if(fits) {footnotes->accept(std::move(trial));bottom=footnotes->bottom();break;}
                    if(!occupied() && !footnotes->pending()) throw std::invalid_argument("Table header/data and footnote starts cannot fit on a page");
                    next_table_page();
                }
            }
            auto emit_row=[&](TableRow row,bool repeated) {
                if(footnotes) {
                    auto trial=footnotes->trial();
                    if(!footnotes->add(trial,row.lines,y+row.height,row.height)) throw std::invalid_argument("Footnote row allocation was not reserved");
                    footnotes->accept(std::move(trial));bottom=footnotes->bottom();
                }
                for(auto& logical:row.rows) { logical.top+=y; logical.repeated|=repeated; result.pages.back().rows.push_back(logical); }
                for(auto& cell:row.cells) { cell.top+=y; cell.repeated|=repeated; result.pages.back().cells.push_back(cell); }
                for(auto& line:row.lines) { shift_line(line,y); line.repeated|=repeated; result.pages.back().lines.push_back(std::move(line)); }
                y+=row.height;
            };
            for(std::size_t band=0;band<rows.size();++band) {
                const auto& row=rows[band];
                if((!footnotes || !footnotes->references(row.lines)) && detail::can_split_row(*document,table,row,body_height-header_height)) {
                    auto fragments=detail::split_row(*document,table,row,bottom-y,body_height-header_height,stop);
                    for(std::size_t n=0;n<fragments.pieces.size();++n) {
                        if(n || fragments.next_page) {
                            next_table_page();
                            for(const auto& header:headers) emit_row(header,true);
                        }
                        emit_row(std::move(fragments.pieces[n]),false);
                    }
                    continue;
                }
                if(row.height>body_height || (band>=header_bands && row.height+header_height>body_height))
                    throw std::invalid_argument("This table row cannot split within the supported cell flow profile: table " +
                        std::to_string(table.id) + ", row " + std::to_string(row.rows.front().row + 1) +
                        ", height " + std::to_string(row.height) + ", available " + std::to_string(body_height-header_height));
                auto fits_row=[&] {
                    if(y+row.height>bottom+.001) return false;
                    if(!footnotes) return true;
                    auto trial=footnotes->trial();return footnotes->add(trial,row.lines,y+row.height,row.height);
                };
                if(!fits_row() && (occupied() || (footnotes && footnotes->pending()))) {
                    next_table_page();
                    if(band>=header_bands) for(const auto& header:headers) emit_row(header,true);
                }
                if(!fits_row()) throw std::invalid_argument("Intact table band and footnote starts cannot fit on a page");
                emit_row(std::move(rows[band]),false);
            }
            std::vector<TableRow>{}.swap(measured_tables[index]);
            continue;
        }
        const auto& p = find_paragraph(*document, block.id);
        if(notes && index==notes->body_blocks) {
            if(footnotes && footnotes->spills()) {
                next_page();while(footnotes->pending()) next_page();
            }
            if(body_height<=note_gap) throw std::invalid_argument("Page body leaves no endnote area");
            if(occupied() && (p.style.layout.page_break_before || y+note_gap+(*spacing)[index].before+measure(index).front().height>bottom)) next_page();
            note_phase=true;body_height-=note_gap;reserve_separator();
        }
        if(note_phase) for(const auto& line:measure(index)) if(line.height>body_height)
            throw std::invalid_argument("Endnote line exceeds page area");
        if (p.style.layout.page_break_before && (!result.pages.back().cells.empty() ||
            std::any_of(result.pages.back().lines.begin(),result.pages.back().lines.end(),[](const auto& line) {return line.height>0;}))) next_page(true);
        const auto& style = p.style.layout;
        // A paragraph-relative float is trialed at the actual paragraph top.
        // Look-ahead caches stay width-independent until their own placement.
        auto wrap_at=[&](double top,std::size_t first) {
            detail::ParagraphWrap wrap{top,{},first};
            for(const auto& [page_index,box]:exclusions) if(page_index==result.pages.size()-1) wrap.exclusions.push_back(box);
            if(!first && paragraph_story(*document,p.id)==body_story) for(const auto& object:document->objects) if(!object.inline_reference && !object.geometry.relative_to_page && !object.geometry.relative_to_margin && object.geometry.wrap==Wrap::square && !float_positions.contains(object.id)) {
                const auto anchor=std::find_if(document->bookmarks.begin(),document->bookmarks.end(),[&](const auto& b) {return b.id==object.anchor;});
                if(anchor->range.first.position.paragraph!=p.id) continue;
                const auto& g=object.geometry;
                wrap.exclusions.push_back({double(page.margin_left+g.x-g.wrap_left),top+g.y-g.wrap_top,double(g.width+g.wrap_left+g.wrap_right),double(g.height+g.wrap_top+g.wrap_bottom)});
            }
            return wrap;
        };
        auto paragraph_wrap=wrap_at(y+(*spacing)[index].before,0);
        // A paragraph can enter an excluded page after starting on an earlier
        // page. Reflow its continuation even when its initial band was unobstructed.
        const bool wrapped=!paragraph_wrap.exclusions.empty() || !exclusions.empty();
        if(wrapped) measured[index]=paragraph_lines(p,fonts,options,page.margin_left,usable,result.issues,stop,nullptr,notes,&paragraph_wrap);
        const auto& lines = measure(index);
        double total = height(lines, 0, lines.size());
        if (style.keep_with_next || style.keep_lines || style.widow_control)
            if (result.profile.find("; pagination-v1") == std::string::npos) result.profile += "; pagination-v1";
        std::vector<std::span<const LineBox>> following_ranges;
        const bool hard_break=std::any_of(lines.begin(),lines.end(),[](const auto& line) {return line.page_break_after;});
        double next_need = style.keep_with_next && !hard_break ? following(index,true,&following_ranges) : 0;
        bool keep_all = !hard_break && style.keep_lines && (*spacing)[index].before + total <= body_height;
        if (occupied() && keep_all && y + (*spacing)[index].before + total > bottom) next_page();
        double required = (*spacing)[index].before + total + (style.keep_with_next ? (*spacing)[index].after + next_need : 0);
        if (required > body_height && style.keep_with_next) {
            following_ranges.clear();next_need=following(index,false,&following_ranges);
        }
        if (occupied() && required <= body_height && y + required > bottom && (style.keep_lines || style.keep_with_next)) next_page();
        y += (*spacing)[index].before;
        if(wrapped && std::abs(y-paragraph_wrap.top)>.001) {
            paragraph_wrap=wrap_at(y,0);measured[index]=paragraph_lines(p,fonts,options,page.margin_left,usable,result.issues,stop,nullptr,notes,&paragraph_wrap);
            total=height(lines,0,lines.size());keep_all=!hard_break && style.keep_lines && total<=body_height;
        }
        auto wrap_page=result.pages.size()-1;std::size_t consumed=0;
        std::size_t first_line = 0;
        while (first_line < lines.size()) {
            check_cancel(stop);
            if(wrapped && wrap_page!=result.pages.size()-1) {
                paragraph_wrap=wrap_at(y,consumed);measured[index]=paragraph_lines(p,fonts,options,page.margin_left,usable,result.issues,stop,nullptr,notes,&paragraph_wrap);
                first_line=0;wrap_page=result.pages.size()-1;total=height(lines,0,lines.size());keep_all=false;
            }
            auto segment_end=first_line;
            do {++segment_end;} while(segment_end<lines.size() && !lines[segment_end-1].page_break_after);
            std::size_t count = 0;
            double used = 0;
            auto trial=footnotes ? footnotes->trial() : detail::FootnotePage{};
            if(footnotes && keep_all && first_line==0) {
                if(footnotes->add(trial,lines,y+total,total)) {count=lines.size();used=total;}
                else if(occupied() || footnotes->pending()) {next_page();continue;}
                else {keep_all=false;trial=footnotes->trial();}
            }
            if(footnotes && !count && !occupied() && style.widow_control && first_line+1<lines.size()) {
                auto pair=trial;const auto amount=lines[first_line].height+lines[first_line+1].height;
                if(footnotes->add(pair,std::span(lines).subspan(first_line,2),y+amount,amount)) {trial=std::move(pair);count=2;used=amount;}
            }
            while (first_line + count < segment_end && y + used + lines[first_line + count].height <= bottom) {
                auto candidate=trial;const auto amount=lines[first_line+count].height;
                if(footnotes && !footnotes->add(candidate,std::span(lines).subspan(first_line+count,1),y+used+amount,amount)) break;
                trial=std::move(candidate);used+=amount;++count;
                if(lines[first_line+count-1].page_break_after) break;
            }
            if (count == 0 && (occupied() || (footnotes && footnotes->pending()))) { next_page(); continue; }
            auto candidate_bottom=footnotes ? footnotes->bottom(trial) : bottom;
            const auto fit = count;
            const auto remaining = segment_end - first_line;
            if (style.widow_control && count < remaining && count > 0) {
                if (remaining - count < 2) count = remaining > 2 ? remaining - 2 : 0;
                if (count < 2 && occupied()) { next_page(); continue; }
                // A page too short for two lines must still consume content.
                if (count < 2) count = fit;
            }
            if(footnotes && count==remaining && next_need>0) {
                auto group=footnotes->trial();
                const auto amount=height(lines,first_line,first_line+count)+(*spacing)[index].after+next_need;
                const auto end=y+amount;
                bool fits=footnotes->add(group,std::span(lines).subspan(first_line,count),end,amount);
                for(const auto range:following_ranges) fits &= footnotes->add(group,range,end,amount);
                if(fits) {footnotes->accept(std::move(group));bottom=footnotes->bottom();candidate_bottom=bottom;}
                else {
                    const auto tail=std::min<std::size_t>(remaining,style.widow_control ? 2 : 1);
                    if(!keep_all && count>=tail+(style.widow_control ? 2 : 1)) {count-=tail;used=height(lines,first_line,first_line+count);}
                    else if(occupied() || footnotes->pending()) {next_page();continue;}
                    else next_need=0;
                }
            }
            if (count == remaining && next_need > 0 && y + used + (*spacing)[index].after + next_need > candidate_bottom) {
                const double group = used + (*spacing)[index].after + next_need;
                if (group <= body_height && occupied()) { next_page(); continue; }
                const auto tail = std::min<std::size_t>(remaining, style.widow_control ? 2 : 1);
                if (!keep_all && count >= tail + (style.widow_control ? 2 : 1) &&
                    (*spacing)[index].after + next_need + height(lines, lines.size() - tail, lines.size()) <= body_height)
                    count -= tail;
            }
            if (count == 0) count = 1;
            if(footnotes) {
                auto actual=footnotes->trial();const auto amount=height(lines,first_line,first_line+count);
                if(footnotes->add(actual,std::span(lines).subspan(first_line,count),y+amount,amount)) {footnotes->accept(std::move(actual));bottom=footnotes->bottom();}
                else if(footnotes->pending() || footnotes->references(std::span(lines).subspan(first_line,count)))
                    throw std::invalid_argument("Reference and first footnote lines cannot fit on a page");
            }
            for (std::size_t part = 0; part < count; ++part) {
                auto line = lines[first_line++];
                if(line.first==0 && paragraph_story(*document,p.id)==body_story) for(const auto& object:document->objects) if(!object.inline_reference && !object.geometry.relative_to_page) {
                    const auto anchor=std::find_if(document->bookmarks.begin(),document->bookmarks.end(),[&](const auto& b) {return b.id==object.anchor;});
                    if(anchor->range.first.position.paragraph!=p.id || float_positions.contains(object.id)) continue;
                    float_positions.emplace(object.id,detail::FloatingPlacement{result.pages.size()-1,y});
                    if(object.geometry.wrap==Wrap::square && !object.geometry.relative_to_margin) {
                        const auto& g=object.geometry;
                        if(g.wrap!=Wrap::square) throw std::invalid_argument("Invalid square exclusion");
                        exclusions.push_back({result.pages.size()-1,{double(page.margin_left+g.x-g.wrap_left),y+g.y-g.wrap_top,double(g.width+g.wrap_left+g.wrap_right),double(g.height+g.wrap_top+g.wrap_bottom)}});
                    }
                }
                if(line.last>line.first) for(const auto& [page_index,box]:exclusions)
                    if(page_index==result.pages.size()-1 && y<box.y+box.height && y+line.height>box.y && line.left<box.x+box.width && line.left+line.width>box.x) y=box.y+box.height;
                if (y + line.height > bottom && occupied()) next_page();
                if (y + line.height > bottom) {
                    result.issues.push_back({LayoutIssueKind::vertical_overflow, {p.id, line.first}});
                    y = body_top;
                }
                consumed=line.last;
                if(consumed<p.text.size() && (p.text[consumed]=='\n' || p.text[consumed]=='\f')) ++consumed;
                line.story=paragraph_story(*document,p.id);
                line.text_column=static_cast<std::uint8_t>(column);
                line.top = y; line.baseline += y;
                if(column) detail::shift_column_line(line,column*(usable+columns.gap));
                y += line.height;
                const bool explicit_break=line.page_break_after;
                result.pages.back().lines.push_back(std::move(line));
                if(explicit_break) next_page(true);
            }
            if (first_line < lines.size() && !lines[first_line-1].page_break_after) next_page();
        }
        y += (*spacing)[index].after;
        std::vector<LineBox>{}.swap(measured[index]);
    }
    if(restart) {
        if(!converged) {
            // No convergence before the end: retain the new terminal checkpoint.
            trace->points.back()=checkpoint();last_changed_page=result.pages.size()-1;
        }
        LayoutResult changed;changed.document=document;changed.options=options;
        const auto first_page=restart->before.flow->points[restart->begin].page;
        changed.pages.assign(result.pages.begin()+first_page,result.pages.begin()+last_changed_page+1);
        for(auto& output:changed.pages) output.borders.clear();
        clip_table_geometry(changed);style_table_geometry(changed);
        for(std::size_t n=0;n<changed.pages.size();++n) result.pages[first_page+n]=std::move(changed.pages[n]);
        for(std::size_t n=first_page;n<result.pages.size();++n) result.pages[n].display_number=n+1;
        result.flow=std::move(trace);result.measured_paragraphs=notes->measured_paragraphs;
        result.reused_paragraphs=document->paragraphs.size()-std::min(document->paragraphs.size(),notes->measured_paragraphs);
        return result;
    }
    if(trace) {trace->points.back()=checkpoint();if(cache) trace->measurements=cache->freeze();result.flow=std::move(trace);}
    if(footnotes) {
        footnotes->finish(result.pages.back(),y);
        while(footnotes->pending()) {result.pages.push_back({});body_top=default_top;footnotes->begin_page(body_top);footnotes->finish(result.pages.back(),body_top);}
    }
    for(auto& table:floating_tables) {
        if(table.page>=result.pages.size()) throw std::invalid_argument("Floating table anchor page is unavailable");
        auto top=table.top;auto& output=result.pages[table.page];
        for(auto& row:table.rows) {
            for(auto& band:row.rows) {band.top+=top;output.rows.push_back(band);}
            for(auto& cell:row.cells) {cell.top+=top;output.cells.push_back(cell);}
            for(auto& line:row.lines) {shift_line(line,top);output.lines.push_back(std::move(line));}
            top+=row.height;
        }
    }
    // Numbering is resolved once from source order, independent of page breaks or
    // repeated table headers. Generated runs reuse normal raster/PDF ink paths;
    // they never enter text clusters, carets or source character coordinates.
    const auto labels=list_labels(*document);
    std::unordered_map<ParagraphId,std::string> markers(labels.begin(),labels.end());
    if(!markers.empty()) result.profile+="; single-level-lists-v1";
    for(auto& output:result.pages) for(auto& line:output.lines) if(line.first==0 && !line.runs.empty()) {
        const auto at=markers.find(line.paragraph);if(at==markers.end()) continue;
        const auto& p=find_paragraph(*document,line.paragraph);
        auto style=find_list(*document,p.list).marker.value_or(p.style.character);style.underline=TextLine::none;style.strike=TextLine::none;style.highlight=0x1000000;
        Paragraph marker{p.id,at->second,p.style};marker.style.character=style;
        auto shaped=ParagraphInput(marker,fonts,options,stop).line(0,marker.text.size(),0);
        const auto left=line.left-list_text_indent(p.style.layout,shaped.width,options)+p.style.layout.first_line_indent;
        if(shaped.width>line.left-left+.001) result.issues.push_back({LayoutIssueKind::horizontal_overflow,{p.id,0}});
        for(auto& run:shaped.runs) {run.x+=left;run.first=0;run.generated=true;}
        line.runs.insert(line.runs.begin(),std::make_move_iterator(shaped.runs.begin()),std::make_move_iterator(shaped.runs.end()));
    }
    clip_table_geometry(result); style_table_geometry(result);
    for(const auto& [page_index,top]:separators) {
        const auto& lines=result.pages[page_index].lines;
        if(std::any_of(lines.begin(),lines.end(),[&](const auto& line) {return find_story(*document,line.story).kind==StoryKind::endnote;}))
            result.pages[page_index].borders.push_back({double(page.margin_left),top,page.margin_left+std::min(2160.,usable/3),top,{BorderLine::solid,10,0}});
    }
    detail::append_page_stories(result,page_sections,float_positions,fonts,note_flow ? &*note_flow : nullptr,stop);

    return result;
}

// Stabilize bookmark-page fields and margin-anchor pages. Each pass uses the same
// immutable source; generated values never rewrite text, caches or history.
static LayoutResult layout_document_impl(Snapshot document,const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::stop_token stop,detail::ParagraphCache* cache) {
    std::unordered_map<FieldId,std::string> values;detail::FramePages frames;
    if(document) for(const auto& field:document->fields) if(field.kind==FieldKind::bookmark_page) values.emplace(field.id,field.cached);
    for(int pass=0;pass<8;++pass) {
        auto result=detail::balanced_columns(document,[&](std::optional<detail::ColumnBalance> balance) {return layout_pass(document,fonts,options,stop,values,balance,frames,cache);});
        const auto next=detail::bookmark_page_values(result);
        const auto next_frames=detail::margin_frame_pages(result);
        if(next==values && next_frames==frames) {
            if(cache) {result.measured_paragraphs=cache->misses;result.reused_paragraphs=cache->hits;result.measurement_cache_bytes=cache->bytes();}
            return result;
        }
        values=next;frames=next_frames;
    }
    throw std::invalid_argument("Page fields or margin-frame pagination did not converge");
}
LayoutResult layout_document(Snapshot document,const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::stop_token stop) {
    return layout_document_impl(std::move(document),fonts,options,stop,nullptr);
}
// Explicit worker context keeps measurement reuse out of canonical state and
// leaves the public cold paginator available for independent equivalence tests.
LayoutResult detail::layout_document_cached(Snapshot document,const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::stop_token stop,ParagraphCache& cache) {
    if(!document) throw std::invalid_argument("Layout requires a snapshot");cache.begin(document);
    return layout_document_impl(std::move(document),fonts,options,stop,&cache);
}

// Reuse a complete trace only for the fixed inline command: topology and all
// flow properties remain unchanged. Backtrack keep chains before resuming.
std::shared_ptr<const LayoutResult> detail::reflow_inline(const LayoutResult& before,Snapshot after,ParagraphId id,const std::vector<FontBinding>& fonts) {
    if(!before.flow || !before.issues.empty() || paragraph_story(*after,id)!=body_story) return {};
    const auto& blocks=find_story(*after,body_story).blocks;
    const auto at=std::find(blocks.begin(),blocks.end(),Block{BlockKind::paragraph,id});
    if(at==blocks.end()) return {};const auto changed=std::size_t(at-blocks.begin());auto begin=changed;
    while(begin && blocks[begin-1].kind==BlockKind::paragraph && find_paragraph(*after,blocks[begin-1].id).style.layout.keep_with_next) --begin;
    const FlowRestart restart{before,begin,changed};
    try {
        auto result=std::make_shared<LayoutResult>(layout_pass(after,fonts,before.options,{}, {},{}, {},nullptr,&restart));
        const auto& prior=find_paragraph(*before.document,id);const auto& current=find_paragraph(*after,id);
        if(prior.characters.empty()!=current.characters.empty()) {
            const std::string flag="; character-spans-v1";const auto flag_at=result->profile.find(flag);
            const bool spans=std::any_of(after->paragraphs.begin(),after->paragraphs.end(),[](const auto& p) {return !p->characters.empty();});
            if(spans && flag_at==std::string::npos) result->profile+=flag;
            if(!spans && flag_at!=std::string::npos) result->profile.erase(flag_at,flag.size());
        }
        return result;
    }
    catch(const LayoutCancelled&) {return {};}
}

// Resolve to an actual stored stop, preserving ambiguity at bidi/wrap boundaries
// instead of fabricating a single universal x for a logical byte position.
Hit hit_test(const LayoutResult& layout, std::size_t page, double x, double y) {
    if (page >= layout.pages.size() || !std::isfinite(x) || !std::isfinite(y)) throw std::out_of_range("Invalid hit-test input");
    const auto& lines = layout.pages[page].lines;
    if (lines.empty()) throw std::invalid_argument("Page has no caret geometry");
    std::size_t selected = 0;
    double nearest = std::numeric_limits<double>::max();
    StoryId cell_story = body_story;
    // Inner rectangles follow their owning outer rectangle. Reverse order chooses
    // the deepest containing story instead of stealing an inner-cell hit.
    for (auto at = layout.pages[page].cells.rbegin(); at != layout.pages[page].cells.rend(); ++at) {
        const auto& cell = *at;
        const auto visible=visible_vertical_bounds(cell);
        if (x >= cell.left && x < cell.left + cell.width && y >= visible.top && y < visible.bottom) {
            cell_story = cell.story; break;
        }
    }
    StoryId frame_story=body_story;
    for(const auto& line:lines) if(find_story(*layout.document,line.story).kind==StoryKind::text_box && line.horizontal_clip && line.vertical_clip &&
        x>=line.horizontal_clip->left && x<line.horizontal_clip->right && y>=line.vertical_clip->top && y<line.vertical_clip->bottom) frame_story=line.story;
    std::optional<std::size_t> fallback;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if(frame_story!=body_story && lines[i].story!=frame_story) continue;
        if(frame_story==body_story && find_story(*layout.document,lines[i].story).kind==StoryKind::text_box) continue;
        if (cell_story != body_story && lines[i].story != cell_story) continue;
        if(!fallback) fallback=i;
        const auto bounds=visible_vertical_bounds(lines[i]);
        if(bounds.bottom<=bounds.top) continue;
        const auto box=line_bounds(lines[i]);
        if(lines[i].horizontal_clip && box.width<=0) continue;
        double distance=std::max({bounds.top-y,y-bounds.bottom,0.});
        if(layout.document->page.columns.count>1 && lines[i].story==body_story) {
            const auto& setup=layout.document->page;const auto& columns=setup.columns;
            const auto width=(double(setup.width)-setup.margin_left-setup.margin_right-(columns.count-1)*double(columns.gap))/columns.count;
            const auto left=setup.margin_left+lines[i].text_column*(width+columns.gap);
            distance=std::hypot(distance,std::max({left-x,x-left-width,0.}));
        }
        if(lines[i].rotation.direction!=CellTextDirection::horizontal) {
            // Blank inline space belongs to its paragraph column too. Glyph-only
            // bounds would pick a neighboring column with differently centered ink.
            const auto& turn=lines[i].rotation;
            const auto band=line_rectangle(lines[i],turn.x,lines[i].top,turn.width,lines[i].height);
            const auto top=std::max(band.y,lines[i].vertical_clip ? lines[i].vertical_clip->top : band.y);
            const auto bottom=std::min(band.y+band.height,lines[i].vertical_clip ? lines[i].vertical_clip->bottom : band.y+band.height);
            distance=std::hypot(std::max({top-y,y-bottom,0.}),std::max({box.x-x,x-box.x-box.width,0.}));
        }
        if (distance < nearest) { nearest = distance; selected = i; }
    }
    if(nearest==std::numeric_limits<double>::max() && fallback) selected=*fallback;
    const auto& line = lines[selected];
    const auto local=inverse_line_point(line,x,y);
    std::size_t stop = 0;
    nearest = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i < line.carets.size(); ++i) {
        const auto distance = std::abs(line.carets[i].x - local.x);
        if (distance < nearest) { nearest = distance; stop = i; }
    }
    return {{line.paragraph, line.carets[stop].byte_offset}, page, selected, stop};
}

// Select visual grapheme cells by their logical interval, then merge adjacent
// cells on each line. Mixed bidi selections may naturally yield separate boxes.
namespace {
// Text and mixed-block selections share exact grapheme projection, bidi merging
// and clipping. Each caller visits retained lines once instead of per paragraph.
void selected_line(std::vector<SelectionBox>& output,const LineBox& line,std::size_t page,std::size_t begin,std::size_t end) {
    const auto bounds=visible_vertical_bounds(line);
    if(bounds.bottom<=bounds.top) return;
    std::vector<SelectionBox> boxes;
    for (const auto& cell : line.clusters)
        if (cell.first>=begin && cell.last<=end && cell.right > cell.left)
        {
            auto box=line_rectangle(line,cell.left,line.top,cell.right-cell.left,line.height);
            if(line.horizontal_clip) {
                const auto left=std::clamp(box.x,line.horizontal_clip->left,line.horizontal_clip->right);
                const auto right=std::clamp(box.x+box.width,left,line.horizontal_clip->right); box.x=left; box.width=right-left;
            }
            const auto top=std::max(box.y,bounds.top),bottom=std::min(box.y+box.height,bounds.bottom);
            if(bottom>top && box.width>0) boxes.push_back({page,box.x,top,box.width,bottom-top});
        }
    const bool rotated=line.rotation.direction!=CellTextDirection::horizontal;
    std::sort(boxes.begin(),boxes.end(),[&](const auto& a,const auto& b) { return rotated ? a.y<b.y : a.x<b.x; });
    for (const auto& box : boxes) {
        if (line.rotation.direction==CellTextDirection::horizontal && !output.empty() && output.back().page == box.page && output.back().y == box.y &&
            box.x <= output.back().x + output.back().width + .001)
            output.back().width = std::max(output.back().width, box.x + box.width - output.back().x);
        else if(rotated && !output.empty() && output.back().page==box.page && output.back().x==box.x && output.back().width==box.width && box.y<=output.back().y+output.back().height+.001)
            output.back().height=std::max(output.back().height,box.y+box.height-output.back().y);
        else output.push_back(box);
    }
}
}
std::vector<SelectionBox> selection_boxes(const LayoutResult& layout, TextRange range) {
    if (!layout.document) throw std::invalid_argument("Layout has no source snapshot");
    const auto owner = paragraph_story(*layout.document, range.first.position.paragraph);
    if (owner != paragraph_story(*layout.document, range.last.position.paragraph)) throw std::invalid_argument("Selection cannot cross stories/cells");
    const auto& blocks = find_story(*layout.document, owner).blocks;
    auto rank = [&](Position p) {
        const auto boundaries = editing_boundaries(*layout.document,p.paragraph);
        if (!std::binary_search(boundaries.begin(), boundaries.end(), p.byte_offset)) throw std::invalid_argument("Selection splits a grapheme");
        const auto i = std::find(blocks.begin(), blocks.end(), Block{BlockKind::paragraph, p.paragraph});
        return std::pair{static_cast<std::size_t>(i - blocks.begin()), p.byte_offset};
    };
    auto first = rank(range.first.position), last = rank(range.last.position);
    if (first > last) std::swap(first, last);
    for (auto i = first.first; i <= last.first; ++i)
        if (blocks[i].kind != BlockKind::paragraph) throw std::invalid_argument("Text selection cannot cross a table");
    std::vector<SelectionBox> output;
    for (std::size_t page = 0; page < layout.pages.size(); ++page) {
        for (const auto& line : layout.pages[page].lines) {
            if (line.story != owner) continue;
            const auto index=rank({line.paragraph,0}).first;
            if(index<first.first || index>last.first) continue;
            selected_line(output,line,page,index==first.first ? first.second : 0,
                index==last.first ? last.second : find_paragraph(*layout.document,line.paragraph).text.size());
        }
    }
    return output;
}

// Reuse exact glyph/rotation clipping for boundary paragraphs. Whole table
// cells cover their nested content once, including continuation occurrences.
std::vector<SelectionBox> selection_boxes(const LayoutResult& layout,const BlockSelection& range) {
    if(!layout.document) throw std::invalid_argument("Layout has no source snapshot");
    const auto& blocks=find_story(*layout.document,range.story).blocks;
    if(range.first>range.last || range.last>=blocks.size()) throw std::invalid_argument("Selection exceeds story blocks");
    std::vector<SelectionBox> result; std::unordered_set<ObjectId> tables;
    std::unordered_map<ParagraphId,std::pair<std::size_t,std::size_t>> intervals;
    for(auto i=range.first;i<=range.last;++i) {
        const auto& block=blocks[i];
        if(block.kind==BlockKind::table) { tables.insert(block.id); continue; }
        const auto& p=find_paragraph(*layout.document,block.id);
        const auto begin=range.first_position.paragraph==p.id ? range.first_position.byte_offset : 0;
        const auto end=range.last_position.paragraph==p.id ? range.last_position.byte_offset : p.text.size();
        const auto boundaries=editing_boundaries(*layout.document,p.id);
        if(begin>end || !std::binary_search(boundaries.begin(),boundaries.end(),begin) || !std::binary_search(boundaries.begin(),boundaries.end(),end))
            throw std::invalid_argument("Block selection splits paragraph graphemes");
        intervals.emplace(p.id,std::pair{begin,end});
    }
    for(std::size_t page=0;page<layout.pages.size();++page) {
        for(const auto& line:layout.pages[page].lines) if(const auto found=intervals.find(line.paragraph); found!=intervals.end())
            selected_line(result,line,page,found->second.first,found->second.second);
        for(const auto& cell:layout.pages[page].cells) if(tables.contains(cell.table)) {
            const auto visible=visible_vertical_bounds(cell);
            if(visible.bottom>visible.top) result.push_back({page,cell.left,visible.top,cell.width,visible.bottom-visible.top});
        }
    }
    return result;
}
} // namespace turjan
