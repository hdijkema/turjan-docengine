// SPDX-License-Identifier: LGPL-3.0-or-later
#include "named_styles_internal.h"
#include "character_format_internal.h"
#include <algorithm>
#include <unordered_set>

namespace turjan {
// Definition lookup never returns a pointer into temporary resolved state.
const NamedStyle& find_named_style(const DocumentState& state, StyleId id) {
    for (const auto& style : state.styles) if (style.id == id) return style;
    throw std::invalid_argument("Unknown named style");
}
// List bindings use the same validated based-on chain as visual style values.
ObjectId named_style_list(const DocumentState& state,StyleId id) {
    for(std::size_t depth=0;id && depth<64;++depth) {const auto& style=find_named_style(state,id);if(style.list) return *style.list;id=style.based_on;}
    if(id) throw std::invalid_argument("Cyclic/excessive numbered style chain");return 0;
}
namespace {
// The patch contains only explicitly authored definition properties.
void overlay(ParagraphLayout& result, const ParagraphLayoutPatch& patch) {
    if (patch.alignment) result.alignment = *patch.alignment;
    if (patch.space_before) result.space_before = *patch.space_before;
    if (patch.space_after) result.space_after = *patch.space_after;
    if (patch.left_indent) result.left_indent = *patch.left_indent;
    if (patch.right_indent) result.right_indent = *patch.right_indent;
    if (patch.first_line_indent) result.first_line_indent = *patch.first_line_indent;
    if (patch.tabs) result.tabs = *patch.tabs;
    if (patch.aligned_tabs) result.aligned_tabs=*patch.aligned_tabs;
    if(patch.auto_space_dn) result.auto_space_dn=*patch.auto_space_dn;
    if(patch.baseline_alignment) result.baseline_alignment=*patch.baseline_alignment;
    if(patch.suppress_auto_hyphens) result.suppress_auto_hyphens=*patch.suppress_auto_hyphens;
    if(patch.auto_before) result.auto_before=*patch.auto_before;
    if(patch.auto_after) result.auto_after=*patch.auto_after;
    if(patch.background) result.background=*patch.background;
    if (patch.page_break_before) result.page_break_before = *patch.page_break_before;
    if (patch.line_spacing) result.line_spacing = *patch.line_spacing;
    if (patch.keep_with_next) result.keep_with_next = *patch.keep_with_next;
    if (patch.keep_lines) result.keep_lines = *patch.keep_lines;
    if (patch.widow_control) result.widow_control = *patch.widow_control;
    if (patch.outline_level) result.outline_level = *patch.outline_level;
    if (patch.contextual_spacing) result.contextual_spacing = *patch.contextual_spacing;
}
// Limit the chain as well as detecting cycles; imported graphs cannot exhaust stack.
ParagraphStyle resolve(const DocumentState& state, StyleId id, std::vector<StyleId>& chain) {
    if (!id) return {};
    if (chain.size() >= 64 || std::find(chain.begin(), chain.end(), id) != chain.end())
        throw std::invalid_argument("Named style base cycle or depth above 64");
    const auto& definition = find_named_style(state, id);
    chain.push_back(id);
    auto result = resolve(state, definition.based_on, chain);
    chain.pop_back();
    result.name = definition.name;
    result.character = apply_character_patch(result.character, definition.character);
    overlay(result.layout, definition.layout);
    result.character_origin = StyleOrigin::named_style;
    result.layout_origin = StyleOrigin::named_style;
    validate_style(result);
    return result;
}
// Definition labels/keys are stable Unicode data, never native menu syntax.
void label(const std::string& value) {
    (void)grapheme_boundaries(value);
    if (value.empty() || value.find_first_of("\n\t") != std::string::npos || value.find_first_not_of(' ') == std::string::npos)
        throw std::invalid_argument("Style name and key must be nonempty single-line text");
}
// Recompute group inheritance while preserving direct groups and all text spans.
ParagraphStyle inherited(const DocumentState& state, const Paragraph& p) {
    const auto resolved = resolve_named_style(state, p.style_definition);
    auto result = p.style;
    result.name = resolved.name;
    if (result.character_origin == StyleOrigin::named_style) result.character = resolved.character;
    if (result.layout_origin == StyleOrigin::named_style) {
        result.layout = resolved.layout;
        result.layout.page_break_before = p.page_break_override.value_or(result.layout.page_break_before);
    }
    return result;
}
// Validate the definition graph independently of caches during a pending update.
void definitions(const DocumentState& state) {
    std::unordered_set<std::string> names, keys;
    std::unordered_set<StyleId> ids;
    for (const auto& style : state.styles) {
        label(style.name); label(style.key);
        if (!style.id || !ids.insert(style.id).second || !names.insert(style.name).second || !keys.insert(style.key).second)
            throw std::invalid_argument("Duplicate style name, key or identity");
        if (style.next) (void)find_named_style(state, style.next);
        (void)resolve_named_style(state, style.id);
    }
}
}

ParagraphStyle resolve_named_style(const DocumentState& state, StyleId id) {
    std::vector<StyleId> chain;
    return resolve(state, id, chain);
}

// Restore/commit requires cache consistency, so workers see one immutable truth.
void detail::validate_named_styles(const DocumentState& state) {
    definitions(state);
    for (const auto& p : state.paragraphs) {
        if ((!p->style_definition && p->page_break_override) || (p->style_definition && inherited(state, *p) != p->style))
            throw std::invalid_argument("Named style cache differs from its definition");
    }
}

// IDs share the document frontier; empty custom keys get a stable generated key.
StyleId Edit::add_named_style(NamedStyle style) {
    style.id = allocate_id();
    if (style.key.empty()) style.key = "custom-" + std::to_string(style.id);
    const auto id = style.id;
    draft_.styles.push_back(std::move(style));
    definitions(draft_);
    changed_ = true;
    return id;
}

// Update descendants and usages in the same private draft/history entry.
void Edit::update_named_style(const NamedStyle& style) {
    const auto& old = find_named_style(draft_, style.id);
    if (old.key != style.key) throw std::invalid_argument("Style key is immutable");
    if (old == style) return;
    std::map<ParagraphId,ObjectId> inherited_lists;
    for(const auto& p:draft_.paragraphs) if(p->style_definition && p->list==named_style_list(draft_,p->style_definition)) inherited_lists.emplace(p->id,p->list);
    for (auto& entry : draft_.styles) if (entry.id == style.id) { entry = style; break; }
    definitions(draft_);
    for (auto& p : draft_.paragraphs) if (p->style_definition) {
        const auto next = inherited(draft_, *p);
        const auto list=inherited_lists.contains(p->id) ? named_style_list(draft_,p->style_definition) : p->list;
        if (next != p->style || list!=p->list) {
            auto replacement = std::make_shared<Paragraph>(*p);
            replacement->style = next;replacement->list=list;
            replacement->characters = detail::compact_characters(replacement->characters, next.character);
            p = std::move(replacement);
        }
    }
    changed_ = true;
}

// Apply resets direct font runs; a page boundary remains an explicit paragraph input.
void Edit::apply_named_style(ParagraphId paragraph, StyleId id, bool reset_characters) {
    auto style = resolve_named_style(draft_, id);
    if (!id) throw std::invalid_argument("Applying a style requires a definition");
    const auto i = index(paragraph);
    const auto& old = *draft_.paragraphs[i];
    auto page_break = old.page_break_override;
    if (!old.style_definition && old.style.layout.page_break_before) page_break = true;
    style.layout.page_break_before = page_break.value_or(style.layout.page_break_before);
    if (old.style_definition == id && old.style == style && old.list==named_style_list(draft_,id) && (!reset_characters || old.characters.empty())) return;
    auto p = std::make_shared<Paragraph>(old);
    p->style = std::move(style); p->list=named_style_list(draft_,id); p->style_definition = id; p->page_break_override = page_break;
    if (reset_characters) p->characters.clear();
    else p->characters = detail::compact_characters(p->characters, p->style.character);
    draft_.paragraphs[i] = std::move(p);
    changed_ = true;
}

// Detach resolved usages; dependent definitions require an explicit rebase first.
void Edit::remove_named_style(StyleId id) {
    (void)find_named_style(draft_, id);
    for (const auto& style : draft_.styles) if (style.id != id && (style.based_on == id || style.next == id))
        throw std::invalid_argument("Reassign styles based on or following this style before deletion");
    for (auto& source : draft_.paragraphs) if (source->style_definition == id) {
        auto p = std::make_shared<Paragraph>(*source);
        p->style_definition = 0; p->page_break_override.reset();
        p->style.character_origin = StyleOrigin::direct;
        p->style.layout_origin = StyleOrigin::direct;
        source = std::move(p);
    }
    std::erase_if(draft_.styles.write(), [id](const auto& style) { return style.id == id; });
    changed_ = true;
}
} // namespace turjan
