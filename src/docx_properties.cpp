// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>
#include <charconv>
#include <limits>
#include <functional>

namespace turjan::docx {
namespace {
constexpr const char *underlines[]{
    "none",         "single",     "double",          "words",    "thick",         "dotted",
    "dottedHeavy",  "dash",       "dashedHeavy",     "dashLong", "dashLongHeavy", "dotDash",
    "dashDotHeavy", "dotDotDash", "dashDotDotHeavy", "wave",     "wavyHeavy",     "wavyDouble"};
constexpr std::pair<const char *, std::uint32_t> highlights[]{
    {"black", 0},          {"blue", 0xff},           {"cyan", 0xffff},       {"green", 0xff00},
    {"magenta", 0xff00ff}, {"red", 0xff0000},        {"yellow", 0xffff00},   {"white", 0xffffff},
    {"darkBlue", 0x80},    {"darkCyan", 0x8080},     {"darkGreen", 0x8000},  {"darkMagenta", 0x800080},
    {"darkRed", 0x800000}, {"darkYellow", 0x808000}, {"darkGray", 0x808080}, {"lightGray", 0xc0c0c0}};
// Index is the standard/contextual/historical/discretionary bit mask.
constexpr const char* ligature_names[]{"none","standard","contextual","standardContextual",
    "historical","standardHistorical","contextualHistorical","standardContextualHistorical",
    "discretional","standardDiscretional","contextualDiscretional","standardContextualDiscretional",
    "historicalDiscretional","standardHistoricalDiscretional","contextualHistoricalDiscretional","all"};
Twips scaled(std::int32_t n, std::int32_t factor) {
    const auto v = std::int64_t(n) * factor;
    if (v < std::numeric_limits<Twips>::min() || v > std::numeric_limits<Twips>::max())
        throw std::invalid_argument("DOCX measurement overflow");
    return static_cast<Twips>(v);
}
std::uint32_t color(std::string_view text) {
    if (text.empty() || text == "auto" || text == "none")
        return automatic_color;
    std::uint32_t result = 0;
    const auto p = std::from_chars(text.data(), text.data() + text.size(), result, 16);
    if (text.size() != 6 || p.ec != std::errc{} || p.ptr != text.data() + text.size())
        throw std::invalid_argument("Invalid DOCX RGB color");
    return result;
}
std::string color_text(std::uint32_t v) {
    if (v == automatic_color)
        return "auto";
    constexpr char digits[] = "0123456789ABCDEF";
    std::string result(6, '0');
    for (int i = 5; i >= 0; --i) {
        result[static_cast<std::size_t>(i)] = digits[v & 15];
        v >>= 4;
    }
    return result;
}
void halfpoints(Node parent, const char *name, Twips v, Context &context) {
    if (v % 10)
        context.issue("half-point-precision", context.part,
                      std::string(name) + " cannot represent this twip value exactly");
    value(parent, name, v / 10);
}
} // namespace
std::uint32_t read_color(std::string_view text) {
    return color(text);
}
// A theme reference can only be flattened safely when the package supplies RGB.
// Without it, strict import refuses; partial import keeps automatic plus a report.
std::uint32_t read_theme_color(Node node, const char* value, const char* theme,
                               const char* code, Context& context) {
    const auto result = color(attr(node, value));
    if (!attr(node, theme).empty()) {
        const bool explicit_rgb = result != automatic_color;
        context.issue(code, context.part,
                      std::string(theme) + (explicit_rgb
                          ? " normalized to explicit RGB fallback"
                          : " has no explicit RGB fallback; theme resolution is not supported"),
                      explicit_rgb ? DocxIssueKind::information : DocxIssueKind::unsupported);
    }
    return result;
}
std::string write_color(std::uint32_t v) {
    return color_text(v);
}
// Map only declared run properties. Style toggle booleans are resolved against
// their current base; direct run properties remain absolute on/off overrides.
CharacterFormatPatch read_character(Node node, const CharacterStyle &base, bool toggle, Context &context) {
    CharacterFormatPatch p;
    bool found_ligatures=false;
    for(auto n:node.children()) if(local(n.name())=="ligatures" && uri(n,n.name())==word2010) {
        if(found_ligatures) throw std::invalid_argument("Duplicate ligature property");found_ligatures=true;
        std::string name;bool found_value=false;
        for(auto a:n.attributes()) if(local(a.name())=="val" && uri(n,a.name(),true)==word2010) {
            if(found_value) throw std::invalid_argument("Duplicate ligature value");name=a.value();found_value=true;
        } else if(std::string_view(a.name())!="xmlns" && !std::string_view(a.name()).starts_with("xmlns:"))
            context.issue("ligature-property",context.part,a.name());
        if(!found_value) throw std::invalid_argument("Missing ligature value");
        const auto at=std::find_if(std::begin(ligature_names),std::end(ligature_names),[&](const auto* value) {return name==value;});
        if(at==std::end(ligature_names)) context.issue("ligature-mode",context.part,name);
        else p.ligatures=static_cast<LigatureMode>(at-std::begin(ligature_names));
        known(n,"",context,context.part);
    }
    auto boolean = [&](const char *name, std::optional<bool> &field, bool old) {
        if (auto n = child(node, name))
            field = toggle ? old != on(n) : on(n);
    };
    if (auto fonts = child(node, "rFonts")) {
        auto family = attr(fonts, "ascii");
        if (family.empty())
            family = attr(fonts, "hAnsi");
        auto theme = attr(fonts, "asciiTheme");
        if (theme.empty())
            theme = attr(fonts, "hAnsiTheme");
        if (!theme.empty()) {
            const auto found = context.theme_fonts.find(theme);
            if (found == context.theme_fonts.end())
                context.issue("theme-font", context.part, "Unresolved theme font " + theme);
            else
                family = found->second;
        }
        if (!family.empty())
            p.family = family;
    }
    boolean("b", p.bold, base.bold);
    boolean("i", p.italic, base.italic);
    boolean("caps", p.all_caps, base.all_caps);
    boolean("smallCaps", p.small_caps, base.small_caps);
    boolean("outline", p.outline, base.outline);
    boolean("shadow", p.shadow, base.shadow);
    boolean("emboss", p.emboss, base.emboss);
    boolean("imprint", p.engrave, base.engrave);
    boolean("vanish", p.hidden, base.hidden);
    if (child(node, "strike") || child(node, "dstrike")) {
        bool single = base.strike == TextLine::single, twice = base.strike == TextLine::double_line;
        if (auto n = child(node, "strike"))
            single = toggle ? single != on(n) : on(n);
        if (auto n = child(node, "dstrike"))
            twice = toggle ? twice != on(n) : on(n);
        if (single && twice)
            context.issue("conflicting-strike", context.part, "Both strike modes are active");
        p.strike = twice ? TextLine::double_line : single ? TextLine::single : TextLine::none;
    }
    if (auto n = child(node, "sz"))
        p.size = scaled(integer(n, "val"), 10);
    if (auto n = child(node, "color")) {
        p.color = read_theme_color(n, "val", "themeColor", "theme-color", context);
    }
    if (auto n = child(node, "highlight")) {
        const auto text = attr(n, "val");
        p.highlight = automatic_color;
        if (text != "none") {
            const auto found = std::find_if(std::begin(highlights), std::end(highlights),
                                            [&](const auto &pair) { return text == pair.first; });
            if (found == std::end(highlights))
                context.issue("highlight-color", context.part, text);
            else
                p.highlight = found->second;
        }
    }
    if (auto n = child(node, "shd")) {
        p.highlight = read_theme_color(n, "fill", "themeFill", "theme-shading", context);
        if (attr(n, "val", "clear") != "clear")
            context.issue("run-shading-pattern", context.part, attr(n, "val"));
    }
    if (auto n = child(node, "u")) {
        const auto text = attr(n, "val", "single");
        const auto found = std::find(std::begin(underlines), std::end(underlines), text);
        if (found == std::end(underlines))
            context.issue("underline-style", context.part, text);
        else
            p.underline = static_cast<TextLine>(found - std::begin(underlines));
        p.underline_color = read_theme_color(n, "color", "themeColor", "theme-underline-color", context);
    }
    if (auto n = child(node, "vertAlign")) {
        const auto text = attr(n, "val");
        if (text == "superscript")
            p.script = ScriptPosition::superscript;
        else if (text == "subscript")
            p.script = ScriptPosition::subscript;
        else if (text == "baseline")
            p.script = ScriptPosition::normal;
        else
            context.issue("script-position", context.part, text);
    }
    if (auto n = child(node, "spacing"))
        p.tracking = integer(n, "val");
    if (auto n = child(node, "w"))
        p.scale_percent = integer(n, "val", 100);
    if (auto n = child(node, "position"))
        p.baseline_raise = scaled(integer(n, "val"), 10);
    if (auto n = child(node, "kern")) {
        p.kerning_minimum = scaled(integer(n, "val"), 10);
        p.kerning = *p.kerning_minimum == 10 ? KerningMode::font_default
                    : *p.kerning_minimum     ? KerningMode::threshold
                                             : KerningMode::disabled;
        if (p.kerning == KerningMode::font_default)
            p.kerning_minimum = 0;
    }
    if (child(node, "lang") || child(node, "noProof"))
        context.issue("proofing-metadata", context.part, "Language/proofing metadata is outside this profile",
                      DocxIssueKind::information);
    const auto cs_bold=child(node,"bCs"),cs_italic=child(node,"iCs");
    if ((cs_bold && (toggle ? base.bold!=on(cs_bold) : on(cs_bold)) != p.bold.value_or(base.bold)) ||
        (cs_italic && (toggle ? base.italic!=on(cs_italic) : on(cs_italic)) != p.italic.value_or(base.italic)))
    {
        // A separate CS face cannot affect a currently ASCII-only run/paragraph
        // mark. Keep real complex-script source explicit rather than guessing.
        auto source=node.parent();if(is_word(source,"pPr")) source=source.parent();
        bool ascii=is_word(source,"r") || is_word(source,"p");
        std::function<void(Node)> inspect=[&](Node n) {
            if(is_word(n,"t")) for(const unsigned char c:std::string_view(n.text().as_string())) if(c>=128) ascii=false;
            for(auto child:n.children()) inspect(child);
        };
        inspect(source);
        context.issue("complex-script-font-style",context.part,ascii ? "Unused complex-script style normalized for ASCII source" : "Separate complex-script bold/italic",ascii ? DocxIssueKind::information : DocxIssueKind::unsupported);
    }
    known(node,
          "rStyle rFonts b bCs i iCs caps smallCaps strike dstrike outline shadow emboss imprint vanish "
          "color spacing w kern position sz szCs highlight u shd vertAlign lang noProof snapToGrid w14:ligatures",
          context, context.part);
    return p;
}
// Preserve paragraph flow constraints and explicit custom left tab stops. Clear
// entries modify the inherited set; other tab alignments/leaders report a gap.
ParagraphLayoutPatch read_layout(Node node, const ParagraphLayout &base, Context &context) {
    ParagraphLayoutPatch p;
    if (auto n = child(node, "jc")) {
        const auto v = attr(n, "val");
        if (v == "left" || v == "start")
            p.alignment = Alignment::left;
        else if (v == "center")
            p.alignment = Alignment::center;
        else if (v == "right" || v == "end")
            p.alignment = Alignment::right;
        else if (v == "both")
            p.alignment = Alignment::justified;
        else
            context.issue("paragraph-alignment", context.part, v);
    }
    if (auto n = child(node, "spacing")) {
        if (!attr(n, "before").empty())
            p.space_before = integer(n, "before");
        if (!attr(n, "after").empty())
            p.space_after = integer(n, "after");
        if (!attr(n, "line").empty()) {
            const auto rule = attr(n, "lineRule", "auto");
            if (rule == "auto" || rule == "exact" || rule == "atLeast")
                p.line_spacing = LineSpacing{rule == "auto"    ? LineSpacingRule::multiple
                                             : rule == "exact" ? LineSpacingRule::exact
                                                               : LineSpacingRule::at_least,
                                             integer(n, "line")};
            else
                context.issue("line-spacing", context.part, rule);
        }
        for(const auto& [name,target]:{std::pair{"beforeAutospacing",&p.auto_before},std::pair{"afterAutospacing",&p.auto_after}}) {
            const auto v=attr(n,name);if(v.empty()) continue;
            if(v!="0" && v!="1" && v!="false" && v!="true" && v!="off" && v!="on") throw std::invalid_argument("Invalid automatic paragraph spacing flag");
            *target=v=="1" || v=="true" || v=="on";
        }
        if (!attr(n, "beforeLines").empty() || !attr(n, "afterLines").empty())
            context.issue("automatic-paragraph-spacing", context.part, "Line/automatic paragraph spacing");
    }
    if(auto n=child(node,"shd")) {
        const auto pattern=attr(n,"val","clear");
        if(pattern=="clear" || pattern=="nil") p.background=pattern=="nil" ? automatic_color : read_theme_color(n,"fill","themeFill","paragraph-shading",context);
        else context.issue("paragraph-shading",context.part,"Patterned paragraph shading requires a later profile");
    }
    if (auto n = child(node, "ind")) {
        auto left = attr(n, "start", attr(n, "left")), right = attr(n, "end", attr(n, "right"));
        if (!left.empty()) {
            p.left_indent = number(left);
        }
        if (!right.empty()) {
            p.right_indent = number(right);
        }
        if (!attr(n, "firstLine").empty())
            p.first_line_indent = integer(n, "firstLine");
        if (!attr(n, "hanging").empty())
            p.first_line_indent = -integer(n, "hanging");
        for (const auto *name : {"leftChars", "rightChars", "firstLineChars", "hangingChars"})
            if (!attr(n, name).empty())
                context.issue("character-indent", context.part, name);
    }
    if (auto tabs = child(node, "tabs")) {
        auto values = base.tabs;auto aligned=base.aligned_tabs;
        for (auto n : tabs.children())
            if (is_word(n, "tab")) {
                const auto pos = integer(n, "pos");
                const auto kind = attr(n, "val", "left");
                values.erase(std::remove(values.begin(), values.end(), pos), values.end());
                std::erase_if(aligned,[&](const auto& tab) {return tab.position==pos;});
                if (kind == "clear")
                    continue;
                if ((kind != "left" && kind!="center" && kind!="right" && kind!="num") || (!attr(n, "leader").empty() && attr(n, "leader") != "none"))
                    context.issue("tab-alignment-leader", context.part, kind + "/" + attr(n, "leader"));
                if (pos < 0 || (pos==0 && (kind=="center" || kind=="right")))
                    context.issue("nonpositive-tab", context.part, std::to_string(pos));
                else if(kind=="center" || kind=="right") aligned.push_back({pos,kind=="center" ? TabAlignment::center : TabAlignment::right});
                else values.push_back(pos);
            }
        std::sort(values.begin(), values.end());
        values.erase(std::unique(values.begin(), values.end()), values.end());
        p.tabs = values;
        std::sort(aligned.begin(),aligned.end(),[](const auto& a,const auto& b) {return a.position<b.position;});p.aligned_tabs=aligned;
    }
    if (auto n = child(node, "keepNext"))
        p.keep_with_next = on(n);
    if (auto n = child(node, "keepLines"))
        p.keep_lines = on(n);
    if (auto n = child(node, "widowControl"))
        p.widow_control = on(n);
    if (auto n = child(node, "outlineLvl"))
        p.outline_level = integer(n, "val");
    if (auto n = child(node, "pageBreakBefore"))
        p.page_break_before = on(n);
    if(auto n=child(node,"autoSpaceDN")) p.auto_space_dn=on(n);
    if(auto n=child(node,"suppressAutoHyphens")) p.suppress_auto_hyphens=on(n);
    if(auto n=child(node,"textAlignment")) {
        const auto v=attr(n,"val","auto");if(v=="auto" || v=="baseline") p.baseline_alignment=v=="baseline";
        else context.issue("paragraph-text-alignment",context.part,v);
    }
    if (auto n = child(node, "contextualSpacing"))
        p.contextual_spacing = on(n);
    if(child(node,"cnfStyle")) {if(!context.table_context) context.issue("table-condition-location",context.part,"Conditional table flags outside a cell");else table_condition(node,context);}
    known(node,
          "pStyle keepNext keepLines pageBreakBefore widowControl tabs spacing ind jc rPr sectPr "
            "contextualSpacing outlineLvl numPr autoSpaceDN textAlignment cnfStyle suppressAutoHyphens shd",
          context, context.part);
    return p;
}
// Overlay only the properties a Word paragraph declared on an inherited layout;
// absent properties keep the base value.
ParagraphLayout apply_layout(ParagraphLayout result, const ParagraphLayoutPatch &p) {
#define APPLY(name)                                                                                          \
    if (p.name)                                                                                              \
    result.name = *p.name
    APPLY(alignment);
    APPLY(space_before);
    APPLY(space_after);
    APPLY(left_indent);
    APPLY(right_indent);
    APPLY(first_line_indent);
    APPLY(tabs);
    APPLY(aligned_tabs);
    APPLY(auto_space_dn);
    APPLY(baseline_alignment);
    APPLY(suppress_auto_hyphens);
    APPLY(auto_before);APPLY(auto_after);APPLY(background);
    APPLY(page_break_before);
    APPLY(line_spacing);
    APPLY(keep_with_next);
    APPLY(keep_lines);
    APPLY(widow_control);
    APPLY(outline_level);
    APPLY(contextual_spacing);
#undef APPLY
    return result;
}
ParagraphLayoutPatch layout_patch(const ParagraphLayout &v) {
    ParagraphLayoutPatch p{v.alignment,v.space_before,v.space_after,v.left_indent,v.right_indent,v.first_line_indent,v.tabs,v.page_break_before,v.line_spacing,v.keep_with_next,v.keep_lines,v.widow_control,v.outline_level,v.contextual_spacing,v.aligned_tabs};
    if(!v.auto_space_dn) p.auto_space_dn=false;
    if(v.baseline_alignment) p.baseline_alignment=true;
    if(v.suppress_auto_hyphens) p.suppress_auto_hyphens=true;
    if(v.auto_before) p.auto_before=true;
    if(v.auto_after) p.auto_after=true;
    if(v.background!=automatic_color) p.background=v.background;
    return p;
}
// Keep only the character properties that differ from the style base, so export
// does not turn inherited formatting into direct overrides.
CharacterFormatPatch difference(const CharacterStyle &style, const CharacterStyle &base) {
    auto p = character_patch(style);
#define OMIT(name)                                                                                           \
    if (style.name == base.name)                                                                             \
    p.name.reset()
    OMIT(family);
    OMIT(size);
    OMIT(bold);
    OMIT(italic);
    OMIT(underline);
    OMIT(strike);
    OMIT(color);
    OMIT(highlight);
    OMIT(script);
    OMIT(underline_color);
    OMIT(shadow);
    OMIT(outline);
    OMIT(emboss);
    OMIT(engrave);
    OMIT(small_caps);
    OMIT(all_caps);
    OMIT(hidden);
    OMIT(scale_percent);
    OMIT(tracking);
    OMIT(baseline_raise);
    OMIT(kerning);
    OMIT(kerning_minimum);
    OMIT(ligatures);
#undef OMIT
    return p;
}
// Emit schema-ordered run properties. Full resolved run differences preserve
// direct formatting while avoiding an unnecessary override of inherited styles.
void write_character(Node node, const CharacterFormatPatch &p, const CharacterStyle &base, bool toggle,
                     Context &context) {
    auto boolean = [&](const char *name, const std::optional<bool> &v, bool old) {
        if (v)
            value(node, name, (toggle ? old != *v : *v) ? 1 : 0);
    };
    if (p.family) {
        auto n = add(node, "rFonts");
        set(n, "ascii", *p.family);
        set(n, "hAnsi", *p.family);
    }
    boolean("b", p.bold, base.bold);
    boolean("i", p.italic, base.italic);
    boolean("caps", p.all_caps, base.all_caps);
    boolean("smallCaps", p.small_caps, base.small_caps);
    if (p.strike) {
        value(node, "strike",
              (toggle ? (base.strike == TextLine::single) != (*p.strike == TextLine::single)
                      : *p.strike == TextLine::single)
                  ? 1
                  : 0);
        value(node, "dstrike",
              (toggle ? (base.strike == TextLine::double_line) != (*p.strike == TextLine::double_line)
                      : *p.strike == TextLine::double_line)
                  ? 1
                  : 0);
    }
    boolean("outline", p.outline, base.outline);
    boolean("shadow", p.shadow, base.shadow);
    boolean("emboss", p.emboss, base.emboss);
    boolean("imprint", p.engrave, base.engrave);
    boolean("vanish", p.hidden, base.hidden);
    if (p.color)
        value(node, "color", color_text(*p.color));
    if (p.tracking)
        value(node, "spacing", *p.tracking);
    if (p.scale_percent)
        value(node, "w", *p.scale_percent);
    if (p.kerning) {
        if (*p.kerning == KerningMode::font_default)
            value(node, "kern", 1);
        else
            halfpoints(node, "kern",
                       *p.kerning == KerningMode::disabled ? 0
                                                           : p.kerning_minimum.value_or(base.kerning_minimum),
                       context);
    }
    if (p.baseline_raise)
        halfpoints(node, "position", *p.baseline_raise, context);
    if (p.size)
        halfpoints(node, "sz", *p.size, context);
    if (p.highlight) {
        const auto found = std::find_if(std::begin(highlights), std::end(highlights),
                                        [&](const auto &pair) { return pair.second == *p.highlight; });
        if (*p.highlight == automatic_color)
            value(node, "highlight", "none");
        else if (found != std::end(highlights))
            value(node, "highlight", found->first);
        else {
            context.issue("highlight-color", context.part, "Arbitrary RGB highlighting maps to run shading");
            auto n = add(node, "shd");
            set(n, "val", "clear");
            set(n, "fill", color_text(*p.highlight));
        }
    }
    if (p.underline || p.underline_color) {
        auto n = add(node, "u");
        set(n, "val", underlines[static_cast<std::size_t>(p.underline.value_or(base.underline))]);
        if (p.underline_color)
            set(n, "color", color_text(*p.underline_color));
    }
    if (p.script)
        value(node, "vertAlign",
              *p.script == ScriptPosition::normal        ? "baseline"
              : *p.script == ScriptPosition::superscript ? "superscript"
                                                         : "subscript");
    if(p.ligatures) {
        if(*p.ligatures==LigatureMode::font_default) {
            if(base.ligatures!=LigatureMode::font_default)
                context.issue("ligature-font-default",context.part,"A shaper-default override above an explicit ligature policy has no OOXML value");
        } else {
            // Emit extension namespaces only for actual policies, preserving
            // unrelated legacy package bytes when no setting was authored.
            auto root=node;while(root.parent().type()!=pugi::node_document) root=root.parent();
            if(!root.attribute("xmlns:w14")) root.append_attribute("xmlns:w14")=word2010;
            if(!root.attribute("xmlns:mc")) root.append_attribute("xmlns:mc")="http://schemas.openxmlformats.org/markup-compatibility/2006";
            if(!root.attribute("mc:Ignorable")) root.append_attribute("mc:Ignorable")="w14";
            auto n=node.append_child("w14:ligatures");n.append_attribute("w14:val")=ligature_names[static_cast<unsigned>(*p.ligatures)];
        }
    }
}
// Respect pPr schema order rather than depending on Word's repair behavior.
void write_layout(Node node, const ParagraphLayoutPatch &p, const std::vector<Twips> &inherited_tabs,const std::vector<AlignedTab>& inherited_aligned) {
    if (p.keep_with_next)
        value(node, "keepNext", *p.keep_with_next ? 1 : 0);
    if (p.keep_lines)
        value(node, "keepLines", *p.keep_lines ? 1 : 0);
    if (p.page_break_before)
        value(node, "pageBreakBefore", *p.page_break_before ? 1 : 0);
    if (p.widow_control)
        value(node, "widowControl", *p.widow_control ? 1 : 0);
    if(p.tabs || p.aligned_tabs) {
        std::map<Twips,std::string> stops;
        for(auto position:p.tabs ? *p.tabs : inherited_tabs) stops[position]="left";
        for(const auto& tab:p.aligned_tabs ? *p.aligned_tabs : inherited_aligned) stops[tab.position]=tab.alignment==TabAlignment::center ? "center" : "right";
        for(auto position:inherited_tabs) if(!stops.contains(position)) stops[position]="clear";
        for(const auto& tab:inherited_aligned) if(!stops.contains(tab.position)) stops[tab.position]="clear";
        if(!stops.empty()) {
            auto n=add(node,"tabs");
            for(const auto& [position,alignment]:stops) {auto tab=add(n,"tab");set(tab,"val",alignment);set(tab,"pos",position);}
        }
    }
    if(p.auto_space_dn) value(node,"autoSpaceDN",*p.auto_space_dn ? 1 : 0);
    if(p.suppress_auto_hyphens) value(node,"suppressAutoHyphens",*p.suppress_auto_hyphens ? 1 : 0);
    if(p.background) {auto n=add(node,"shd");set(n,"val","clear");set(n,"fill",write_color(*p.background));}
    if (p.space_before || p.space_after || p.line_spacing || p.auto_before || p.auto_after) {
        auto n = add(node, "spacing");
        if(p.auto_before) set(n,"beforeAutospacing",*p.auto_before ? 1 : 0);
        if(p.auto_after) set(n,"afterAutospacing",*p.auto_after ? 1 : 0);
        if (p.space_before)
            set(n, "before", *p.space_before);
        if (p.space_after)
            set(n, "after", *p.space_after);
        if (p.line_spacing) {
            set(n, "line", p.line_spacing->value);
            set(n, "lineRule",
                p.line_spacing->rule == LineSpacingRule::multiple ? "auto"
                : p.line_spacing->rule == LineSpacingRule::exact  ? "exact"
                                                                  : "atLeast");
        }
    }
    if (p.left_indent || p.right_indent || p.first_line_indent) {
        auto n = add(node, "ind");
        if (p.left_indent)
            set(n, "left", *p.left_indent);
        if (p.right_indent)
            set(n, "right", *p.right_indent);
        if (p.first_line_indent)
            set(n, *p.first_line_indent < 0 ? "hanging" : "firstLine",
                std::abs(std::int64_t(*p.first_line_indent)));
    }
    if (p.alignment) {
        constexpr const char *names[]{"left", "center", "right", "both"};
        value(node, "jc", names[static_cast<std::size_t>(*p.alignment)]);
    }
    if (p.contextual_spacing)
        value(node, "contextualSpacing", *p.contextual_spacing ? 1 : 0);
    if(p.baseline_alignment) value(node,"textAlignment",*p.baseline_alignment ? "baseline" : "auto");
    if (p.outline_level)
        value(node, "outlineLvl", *p.outline_level);
}
} // namespace turjan::docx
