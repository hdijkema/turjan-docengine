// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "turjan/fields.h"
#include "hyperlink_internal.h"
#include "turjan/notes.h"
#include <algorithm>
#include <cctype>
#include <functional>
#include <limits>

namespace turjan::docx {
// Match Word's w:t whitespace policy before assigning canonical byte offsets.
// Explicit tab/break elements remain structural; preserved text stays verbatim.
static std::string run_text(Node node) {
    bool preserve=false;
    for(auto parent=node;parent;parent=parent.parent()) {
        bool found=false;
        for(const auto attribute:parent.attributes())
            if(local(attribute.name())=="space" && uri(parent,attribute.name(),true)=="http://www.w3.org/XML/1998/namespace") {
                const std::string_view mode=attribute.value();
                if(mode!="preserve" && mode!="default") throw std::invalid_argument("Invalid xml:space value");
                preserve=mode=="preserve";found=true;break;
            }
        if(found) break;
    }
    std::string result=node.text().as_string();
    if(preserve) return result;
    for(auto& character:result) if(character=='\t' || character=='\r' || character=='\n') character=' ';
    const auto first=result.find_first_not_of(' ');
    if(first==result.npos) return {};
    return result.substr(first,result.find_last_not_of(' ')-first+1);
}
// The object budget is relative to the first identity, so a high start remains valid.
ObjectId Reader::id() {
    if (next - first > 1000000)
        throw std::invalid_argument("DOCX object count exceeds profile");
    return next++;
}
// Resolve explicit document defaults and only style chains used by actual text.
// Unused gallery definitions cannot accidentally turn into applied formatting.
void Reader::read_styles() {
    defaults.character.family = "Times New Roman";
    defaults.character.size = 240;
    defaults.layout.widow_control = true;
    const auto theme_part = related(parts, main_part, "theme");
    if (!theme_part.empty()) {
        const auto doc = xml(parts.at(theme_part));
        std::function<void(Node)> visit = [&](Node node) {
            const auto key = local(node.name());
            if(key=="clrScheme" && uri(node,node.name())=="http://schemas.openxmlformats.org/drawingml/2006/main")
                for(auto slot:node.children()) for(auto color:slot.children()) {
                    const auto type=local(color.name());const auto value=color.attribute(type=="sysClr" ? "lastClr" : "val");
                    if((type=="srgbClr" || type=="sysClr") && value) context.theme_colors.emplace(local(slot.name()),read_color(value.value()));
                }
            if (key == "majorFont" || key == "minorFont")
                for (auto latin : node.children())
                    if (local(latin.name()) == "latin") {
                        const auto family = std::string(latin.attribute("typeface").value());
                        for (const auto *script : {"Ascii", "HAnsi"})
                            context
                                .theme_fonts[(key == "majorFont" ? "major" : "minor") + std::string(script)] =
                                family;
                    }
            for (auto n : node.children())
                if (n.type() == pugi::node_element)
                    visit(n);
        };
        visit(doc.document_element());
    }
    styles_part = related(parts, main_part, "styles");
    if (styles_part.empty())
        return;
    styles = xml(parts.at(styles_part));
    const auto root = styles.document_element();
    if (!is_word(root, "styles"))
        throw std::invalid_argument("Invalid DOCX styles root");
    const auto old = context.part;
    context.part = styles_part;
    if (auto doc = child(root, "docDefaults")) {
        if(child(child(child(doc,"pPrDefault"),"pPr"),"numPr")) context.issue("style-numbering",styles_part,"Numbering in document defaults");
        defaults.character =
            apply_character_patch(defaults.character, read_character(child(child(doc, "rPrDefault"), "rPr"),
                                                                     defaults.character, false, context));
        defaults.layout = apply_layout(
            defaults.layout, read_layout(child(child(doc, "pPrDefault"), "pPr"), defaults.layout, context));
    }
    for (auto node : root.children())
        if (is_word(node, "style")) {
            const auto key = attr(node, "styleId");
            if (key.empty() || !style_nodes.emplace(key, node).second)
                throw std::invalid_argument("Invalid/duplicate DOCX style id");
            if (attr(node, "type") == "paragraph" && attr(node, "default") == "1")
                default_style = key;
        }
    context.part = old;
}
// Keep paragraph style names/base/next links. Paragraph-style on/off overrides
// follow the absolute values observed in Word open/save reference captures.
StyleId Reader::style(std::string key) {
    if (key.empty())
        return 0;
    if (active_styles.contains(key))
        throw std::invalid_argument("Cyclic DOCX style inheritance");
    if (const auto found = style_ids.find(key); found != style_ids.end())
        return found->second;
    const auto found = style_nodes.find(key);
    if (found == style_nodes.end()) {
        context.issue("missing-style", styles_part, key);
        return 0;
    }
    const auto node = found->second;
    if (attr(node, "type") != "paragraph") {
        context.issue("style-type", styles_part, key);
        return 0;
    }
    if (active_styles.size() >= 64)
        throw std::invalid_argument("DOCX style chain exceeds profile");
    active_styles.insert(key);
    const auto base_key = attr(child(node, "basedOn"), "val");
    const auto base_id = style(base_key);
    const auto base = base_id ? resolve_named_style(state, base_id) : defaults;
    NamedStyle result;
    result.id = id();
    result.key = "docx:" + key;
    result.name = attr(child(node, "name"), "val", key);
    result.based_on = base_id;
    // Imported root definitions need explicit defaults because the engine's
    // fallback is not the package's Word document default font/spacing.
    const auto old = context.part;
    context.part = styles_part;
    result.character = read_character(child(node, "rPr"), base.character, false, context);
    result.layout = read_layout(child(node, "pPr"), base.layout, context);
    if(child(child(node,"pPr"),"numPr")) {
        auto resolved=base;resolved.character=apply_character_patch(base.character,result.character);resolved.layout=apply_layout(base.layout,result.layout);
        result.list=numbering(child(node,"pPr"),resolved);
        if(!result.layout.left_indent) result.layout.left_indent=resolved.layout.left_indent;
        if(!result.layout.first_line_indent) result.layout.first_line_indent=resolved.layout.first_line_indent;
        if(!result.layout.tabs) result.layout.tabs=resolved.layout.tabs;
    }
    if (!base_id) {
        const auto c = apply_character_patch(defaults.character, result.character);
        const auto p = apply_layout(defaults.layout, result.layout);
        result.character = character_patch(c);
        if(c.ligatures==LigatureMode::font_default) result.character.ligatures.reset();
        const auto authored_contextual = result.layout.contextual_spacing;
        result.layout = layout_patch(p);
        // Root defaults need a true override, but do not manufacture an authored
        // false from the engine default when the package never specified it.
        if (!authored_contextual && !p.contextual_spacing) result.layout.contextual_spacing.reset();
    }
    context.part = old;
    if (std::any_of(state.styles.begin(), state.styles.end(),
                    [&](const auto &s) { return s.name == result.name; })) {
        context.issue("duplicate-style-name", styles_part, result.name);
        result.name += " (" + key + ")";
    }
    const auto result_id = result.id;
    state.styles.push_back(std::move(result));
    style_ids[key] = result_id;
    active_styles.erase(key);
    const auto next_key = attr(child(node, "next"), "val");
    const auto next_id = next_key == key ? result_id : style(next_key);
    for (auto &s : state.styles)
        if (s.id == result_id) {
            s.next = next_id;
            break;
        }
    return result_id;
}
// Character styles are not part of the canonical model. Their basedOn chain is flattened
// into direct formatting on top of the paragraph's resolved base, so appearance stays.
CharacterStyle Reader::character_style(const std::string &key, CharacterStyle format, std::size_t depth) {
    const auto found = style_nodes.find(key);
    if (found == style_nodes.end()) {
        context.issue("missing-style", styles_part, key);
        return format;
    }
    if (attr(found->second, "type") != "character") {
        context.issue("style-type", styles_part, key);
        return format;
    }
    if (depth >= 16)
        throw std::invalid_argument("DOCX character style chain exceeds profile");
    const auto base_key = attr(child(found->second, "basedOn"), "val");
    if (!base_key.empty())
        format = character_style(base_key, format, depth + 1);
    const auto old = context.part;
    context.part = styles_part;
    const auto patch = read_character(child(found->second, "rPr"), format, true, context);
    context.part = old;
    return apply_character_patch(format, patch);
}
// Resolve one run (or paragraph mark): the character style first, then direct properties.
// The lost style link is reported as information because the formatting itself is kept.
CharacterStyle Reader::run_format(Node properties, CharacterStyle format) {
    const auto key = attr(child(properties, "rStyle"), "val");
    if (!key.empty()) {
        format = character_style(key, format, 0);
        context.issue("character-style-link", context.part, key + " (flattened into direct formatting)",
                      DocxIssueKind::information);
    }
    return apply_character_patch(format, read_character(properties, format, false, context));
}
// Reconstruct paragraph text once. Every run range is expressed in UTF-8 bytes;
// tabs and explicit line breaks retain their canonical characters.
void Reader::paragraph(Node source, StoryId owner) {
    context.check();
    const auto old_table_context=context.table_context;context.table_context=find_story(state,owner).kind==StoryKind::table_cell;
    auto paragraph = std::make_shared<Paragraph>();
    paragraph->id = owner == body_story && !root_paragraph && fixed_root ? 1 : id();
    if (owner == body_story)
        root_paragraph = true;
    const auto properties = child(source, "pPr");
    auto key = attr(child(properties, "pStyle"), "val", default_style);
    paragraph->style_definition = style(key);
    paragraph->style =
        paragraph->style_definition ? resolve_named_style(state, paragraph->style_definition) : defaults;
    if(table_character) {
        auto value=*table_character;
        std::function<void(const std::string&,std::size_t)> overlay=[&](const std::string& style_key,std::size_t depth) {
            if(style_key.empty()) return;if(depth>64) throw std::invalid_argument("Table paragraph style chain exceeds profile");
            const auto at=style_nodes.find(style_key);if(at==style_nodes.end()) return;
            overlay(attr(child(at->second,"basedOn"),"val"),depth+1);
            value=apply_character_patch(value,read_character(child(at->second,"rPr"),value,false,context));
        };
        overlay(key,0);
        if(value!=paragraph->style.character) {paragraph->style.character=value;paragraph->style.character_origin=StyleOrigin::direct;}
    }
    const auto base = paragraph->style.character;
    const auto base_layout = paragraph->style.layout;
    paragraph->list=child(properties,"numPr") ? numbering(properties,paragraph->style) : named_style_list(state,paragraph->style_definition);
    paragraph->style.layout =
        apply_layout(paragraph->style.layout, read_layout(properties, paragraph->style.layout, context));
    if (paragraph->style.layout != base_layout)
        paragraph->style.layout_origin = StyleOrigin::direct;
    if (paragraph->style_definition && child(properties, "pageBreakBefore"))
        paragraph->page_break_override = on(child(properties, "pageBreakBefore"));
    if (auto boundary=child(properties,"sectPr")) {
        if(owner!=body_story) context.issue("cell-section",context.part,"Section boundary outside body");
        else {
            if(child(boundary,"footnotePr") || child(boundary,"endnotePr")) context.issue("section-note-policy",context.part,"Section-local note policies require a later profile");
            paragraph->section_end=section(boundary);
        }
    }
    struct ParsedField {std::string instruction,result;CharacterStyle style;bool separated=false;std::optional<DateControl> date;std::optional<ContentControl> control;};
    std::vector<ParsedField> field_stack;
    auto append = [&](std::string text, const CharacterStyle &format) {
        if(!field_stack.empty()) {
            auto& field=field_stack.back();if(!field.separated) throw std::invalid_argument("Text in field instruction without separator");
            if(field.result.empty()) field.style=format;field.result+=text;return;
        }
        const auto first = paragraph->text.size();
        paragraph->text += text;
        const auto last = paragraph->text.size();
        if (last > first && format != paragraph->style.character) {
            if (!paragraph->characters.empty() && paragraph->characters.back().last == first &&
                paragraph->characters.back().style == format)
                paragraph->characters.back().last = last;
            else
                paragraph->characters.push_back({first, last, format});
        }
    };
    auto finish_field=[&] {
        if(field_stack.size()!=1) throw std::invalid_argument("Unbalanced or nested field");
        auto source=std::move(field_stack.back());field_stack.pop_back();
        auto instruction=source.instruction;const auto first=instruction.find_first_not_of(" \t\n");
        const auto keyword=first==instruction.npos ? std::string{} : instruction.substr(first,instruction.find_first_of(" \t\n",first)-first);
        FieldKind kind=FieldKind::cached;
        if(keyword=="PAGE") kind=FieldKind::page;
        else if(keyword=="PAGEREF") kind=FieldKind::bookmark_page;
        else if(keyword=="NUMPAGES") kind=FieldKind::num_pages;
        else if(keyword!="DOCPROPERTY" && keyword!="PAGEREF" && !source.date && !source.control) {
            context.issue("field-instruction",context.part,"Unsupported field instruction");append(source.result,source.style);return;
        }
        const Position at{paragraph->id,paragraph->text.size()};append(std::string(note_reference_character),source.style);
        Field field{id(),kind,{at},0,true,source.instruction,source.result};field.date=source.date;field.control=source.control;
        if(keyword=="PAGEREF") field_targets.emplace(field.id,page_reference_target(instruction,context));
        if(keyword=="DOCPROPERTY") {
            auto key=instruction.substr(first+keyword.size());const auto begin=key.find_first_not_of(" \t");
            if(begin==key.npos) throw std::invalid_argument("Missing document property name");
            key=key.substr(begin);
            if(key.front()=='"') {const auto end=key.find('"',1);if(end==key.npos) throw std::invalid_argument("Unclosed document property name");field.property=key.substr(1,end-1);}
            else field.property=key.substr(0,key.find_first_of(" \t"));
            if(!state.properties.contains(field.property)) context.issue("missing-document-property",context.part,"Field refers to an absent custom property");
        }
        state.fields.push_back(std::move(field));
    };
    int hyperlink_depth=0;
    std::function<void(Node, CharacterStyle)> content = [&](Node parent, CharacterStyle format) {
        for (auto node : parent.children())
            if (node.type() == pugi::node_element) {
                context.check();
                if (is_word(node, "pPr") || is_word(node, "rPr"))
                    continue;
                if (is_word(node, "r"))
                    content(node, run_format(child(node, "rPr"), format));
                else if(is_word(node,"fldChar")) {
                    const auto type=attr(node,"fldCharType");
                    if(type=="begin") {if(!field_stack.empty()) {context.issue("nested-field",context.part,"Nested field instruction");throw DocxUnsupported(context.issues);}field_stack.push_back({{}, {},format});}
                    else if(type=="separate") {
                        if(field_stack.empty() || field_stack.back().separated) throw std::invalid_argument("Invalid field separator");
                        field_stack.back().separated=true;const auto first=field_stack.back().instruction.find_first_not_of(" \t\n");
                        if(first!=std::string::npos && field_stack.back().instruction.substr(first,3)=="TOC" &&
                           (first+3==field_stack.back().instruction.size() || std::string_view(" \t\n").find(field_stack.back().instruction[first+3])!=std::string_view::npos)) {
                            begin_index(std::move(field_stack.back().instruction),{paragraph->id,paragraph->text.size()},owner);field_stack.pop_back();
                        }
                    }
                    else if(type=="end") {
                        if(field_stack.empty()) end_index({paragraph->id,paragraph->text.size()},owner);
                        else {if(!field_stack.back().separated) throw std::invalid_argument("Invalid field end");finish_field();}
                    }
                    else throw std::invalid_argument("Invalid field character type");
                } else if(is_word(node,"instrText")) {
                    if(field_stack.empty() || field_stack.back().separated) throw std::invalid_argument("Field instruction outside begin/separate");field_stack.back().instruction+=node.text().as_string();
                } else if(is_word(node,"fldSimple")) {
                    if(!field_stack.empty()) {context.issue("nested-field",context.part,"Nested simple field");throw DocxUnsupported(context.issues);}
                    field_stack.push_back({attr(node,"instr"),{},format,true});content(node,format);finish_field();
                }
                else if (is_word(node, "hyperlink")) {
                    const auto first=paragraph->text.size();
                    if(hyperlink_depth) { context.issue("nested-hyperlink",context.part,"Nested hyperlink target"); content(node,format); continue; }
                    std::string identity;
                    for(auto a:node.attributes()) if(local(a.name())=="id" &&
                        (uri(node,a.name(),true)=="http://schemas.openxmlformats.org/officeDocument/2006/relationships" ||
                         uri(node,a.name(),true)=="http://purl.oclc.org/ooxml/officeDocument/relationships")) identity=a.value();
                    auto target=identity.empty() ? std::string{} : external_hyperlink(parts,context.part,identity);
                    const auto anchor=attr(node,"anchor");if(!anchor.empty()) target+="#"+anchor;
                    if(!attr(node,"docLocation").empty() || !attr(node,"tgtFrame").empty())
                        context.issue("hyperlink-navigation",context.part,"Document location or target frame");
                    const auto history=attr(node,"history");
                    if(!history.empty() && history!="0" && history!="1" && history!="false" && history!="true" && history!="off" && history!="on")
                        throw std::invalid_argument("Invalid hyperlink history boolean");
                    ++hyperlink_depth;content(node,format);--hyperlink_depth;
                    if(target.empty()) context.issue("hyperlink-target",context.part,"Hyperlink has no target");
                    else if(first<paragraph->text.size()) paragraph->hyperlinks.push_back({first,paragraph->text.size(),std::move(target),attr(node,"tooltip")});
                }
                else if (is_word(node, "t"))
                {
                    // The marker run owns its optional single NBSP suffix; other
                    // whitespace remains ordinary, editable source text.
                    if(active_note && (is_word(node.previous_sibling(),"footnoteRef") || is_word(node.previous_sibling(),"endnoteRef")) &&
                       std::string_view(node.text().as_string())=="\xc2\xa0") {
                        for(auto& object:state.objects) if(object.id==active_note) object.note_marker->gap=true;
                    } else append(run_text(node), format);
                }
                else if(is_word(node,"footnoteReference") || is_word(node,"endnoteReference")) {
                    if(note_reference(node,{paragraph->id,paragraph->text.size()},owner)) append(std::string(note_reference_character),format);
                }
                else if(is_word(node,"footnoteRef") || is_word(node,"endnoteRef")) {
                    if(!active_note) throw std::invalid_argument("Note body marker outside an owned note");
                    const auto& object=find_object(state,active_note);
                    if(marker_seen || owner!=object.content || !find_story(state,owner).blocks.empty() || !paragraph->text.empty() ||
                       is_word(node,"endnoteRef")!=(object.kind==AnchoredKind::endnote)) throw std::invalid_argument("Invalid/duplicate/misplaced note body marker");
                    for(auto a:node.attributes()) if(std::string_view(a.name())!="xmlns" && !std::string_view(a.name()).starts_with("xmlns:")) context.issue("note-property",context.part,a.name());
                    known(node,"",context,context.part);marker_seen=true;
                    for(auto& target:state.objects) if(target.id==active_note) target.note_marker=NoteMarker{format,false};
                }
                else if (is_word(node,"drawing")) {
                    const Position at{paragraph->id,paragraph->text.size()};
                    if(!text_frame(node,at) && picture(node,at) && state.objects.back().inline_reference) append(std::string(note_reference_character),format);
                }
                else if(is_word(node,"pict")) legacy_frame(node,{paragraph->id,paragraph->text.size()});
                else if (is_word(node, "tab"))
                    append("\t", format);
                else if (is_word(node, "br") || is_word(node, "cr")) {
                    const auto type = attr(node, "type", "textWrapping");
                    if ((type != "textWrapping" && type != "page") ||
                        (type!="page" && !attr(node, "clear").empty() && attr(node, "clear") != "none"))
                        context.issue("inline-page-column-break", main_part, type);
                    append(type=="page" ? "\f" : "\n", format);
                } else if (is_word(node, "noBreakHyphen"))
                    append("\xe2\x80\x91", format);
                else if (is_word(node, "softHyphen"))
                    append("\xc2\xad", format);
                else if (is_word(node, "bookmarkStart")) {
                    const auto identity = context.part+"#"+attr(node, "id"), name = attr(node, "name");
                    if (attr(node,"id").empty() || name.empty() ||
                        !bookmarks
                             .emplace(
                                 identity,
                                 BookmarkSource{name, {{paragraph->id, paragraph->text.size()}}, {}, false})
                             .second)
                        throw std::invalid_argument("Invalid DOCX bookmark start");
                } else if (is_word(node, "bookmarkEnd")) {
                    const auto found = bookmarks.find(context.part+"#"+attr(node, "id"));
                    if (found == bookmarks.end() || found->second.ended)
                        throw std::invalid_argument("Invalid DOCX bookmark end");
                    found->second.last = {{paragraph->id, paragraph->text.size()}};
                    found->second.ended = true;
                } else if (is_word(node, "proofErr") ||
                           is_word(node, "lastRenderedPageBreak")) { /* Derived/proofing markers are not
                                                                        document text. */
                } else if((local(node.name())=="oMath" || local(node.name())=="oMathPara") && uri(node,node.name())=="http://schemas.openxmlformats.org/officeDocument/2006/math") {
                    const Position at{paragraph->id,paragraph->text.size()};auto face=format;face.family="Cambria Math";face.bold=false;face.italic=false;math(node,at,face);append(std::string(note_reference_character),face);
                } else if(local(node.name())=="AlternateContent" && uri(node,node.name())=="http://schemas.openxmlformats.org/markup-compatibility/2006") {
                    Node selected;
                    for(auto choice:node.children()) if(local(choice.name())=="Choice") {
                        const auto capabilities=std::string_view(choice.attribute("Requires").value());
                        if(capabilities=="wps" && uri(choice,"wps:shape")=="http://schemas.microsoft.com/office/word/2010/wordprocessingShape") {selected=choice;break;}
                    }
                    if(selected) content(selected,format);else context.issue("alternate-content",context.part,"Unsupported alternate-content capability");
                } else if(is_word(node,"sdt")) {
                    if(!field_stack.empty()) throw std::invalid_argument("Nested content control");
                    const auto control=read_control(node,context);ParsedField field{"CONTROL",{},format,true};field.control=control;
                    if(control.kind==ControlKind::date) {
                        const auto date=child(child(node,"sdtPr"),"date");known(date,"dateFormat lid calendar storeMappedDataAs",context,context.part);
                        field.instruction="DATE";field.date=DateControl{attr(date,"fullDate"),attr(child(date,"dateFormat"),"val"),attr(child(date,"lid"),"val"),attr(child(date,"calendar"),"val"),attr(child(date,"storeMappedDataAs"),"val")};
                    }
                    field_stack.push_back(std::move(field));content(child(node,"sdtContent"),format);finish_field();
                } else {
                    context.issue("inline-feature", context.part, node.name());
                    if (is_word(node, "hyperlink") || is_word(node, "ins") || is_word(node, "sdtContent") ||
                        is_word(node, "smartTag"))
                        content(node, format);
                    else if (is_word(node, "sdt"))
                        content(child(node, "sdtContent"), format);
                }
            }
    };
    content(source, base);
    if(!field_stack.empty()) throw std::invalid_argument("Unclosed field");
    paragraph->hyperlinks=detail::compact_hyperlinks(paragraph->hyperlinks);
    validate_hyperlink_spans(*paragraph);
    if (paragraph->text.empty()) {
        paragraph->style.character = run_format(child(properties, "rPr"), base);
        if (paragraph->style.character != base)
            paragraph->style.character_origin = StyleOrigin::direct;
    }
    state.paragraphs.push_back(paragraph);
    for (auto &s : state.stories)
        if (s.id == owner) {
            s.blocks.push_back({BlockKind::paragraph, paragraph->id});
            break;
        }
    read_frames(paragraph->id);context.table_context=old_table_context;
}
// Follow block order without retaining references across registry growth. Nested
// inference uses the cell text extent rather than the root page width.
void Reader::story(Node source, StoryId owner, std::size_t depth, Twips available) {
    if (!available)
        available = state.page.width - state.page.margin_left - state.page.margin_right;
    if (depth > 16)
        throw std::invalid_argument("DOCX table nesting exceeds 16 levels");
    for (auto node : source.children())
        if (node.type() == pugi::node_element) {
            context.check();
            if (is_word(node, "p"))
                paragraph(node, owner);
            else if (is_word(node, "tbl")) {
                const auto table_id = table(node, available, depth);
                for (auto &s : state.stories)
                    if (s.id == owner) {
                        s.blocks.push_back({BlockKind::table, table_id});
                        break;
                    }
            } else if(is_word(node,"bookmarkEnd")) {
                const auto found=bookmarks.find(context.part+"#"+attr(node,"id"));
                const auto& blocks=find_story(state,owner).blocks;
                if(found==bookmarks.end() || found->second.ended || blocks.empty() || blocks.back().kind!=BlockKind::paragraph)
                    throw std::invalid_argument("Invalid block bookmark end");
                const auto& paragraph=find_paragraph(state,blocks.back().id);
                found->second.last={{paragraph.id,paragraph.text.size()}};found->second.ended=true;
            } else if (is_word(node, "sectPr")) {
                if (owner != body_story)
                    context.issue("cell-section", main_part, "Section properties inside a cell");
            } else if (is_word(node, "tcPr")) { /* Read by the table converter. */
            } else if (is_word(node, "sdt")) {
                const auto properties=child(node,"sdtPr"),object=child(properties,"docPartObj");
                const bool footer_gallery=find_story(state,owner).kind==StoryKind::footer && attr(child(object,"docPartGallery"),"val")=="Page Numbers (Bottom of Page)";
                if(footer_gallery) context.issue("footer-gallery",context.part,"Page-number building block normalized to editable footer paragraphs",DocxIssueKind::information);
                else context.issue("content-control", context.part, "Structured document content control");
                story(child(node, "sdtContent"), owner, depth, available);
            } else
                context.issue("block-feature", main_part, node.name());
        }
    const auto found = std::find_if(state.stories.begin(), state.stories.end(),
                                    [&](const auto &s) { return s.id == owner; });
    if (found->blocks.empty())
        paragraph({}, owner);
}
// Read the single supported page section; flow-affecting alternatives report gaps.
void Reader::page(Node source) {
    note_properties(source,main_part);
    if(!sectioned) read_header(source);
    if (auto size = child(source, "pgSz")) {
        state.page.width = integer(size, "w", state.page.width);
        state.page.height = integer(size, "h", state.page.height);
    }
    if (auto margins = child(source, "pgMar")) {
        state.page.margin_left = integer(margins, "left", state.page.margin_left);
        state.page.margin_right = integer(margins, "right", state.page.margin_right);
        state.page.margin_top = integer(margins, "top", state.page.margin_top);
        state.page.margin_bottom = integer(margins, "bottom", state.page.margin_bottom);
        // Signed top/bottom margins are valid Word fixed-margin semantics. The
        // current page model cannot retain their header/footer overlap policy.
        if(state.page.margin_top<0 || state.page.margin_bottom<0) {
            context.issue("fixed-page-margins", main_part, "Negative Word top/bottom margins require fixed-margin/header flow");
            throw DocxUnsupported(context.issues);
        }
        if (integer(margins, "gutter"))
            context.issue("page-gutter", main_part, "Page gutter");
    }
    state.page.columns=read_columns(source,context);
    if (auto grid = child(source, "docGrid"))
        if (attr(grid, "type", "default") != "default")
            context.issue("document-grid", main_part, "Line/character document grid");
    if(auto protection=child(source,"formProt")) {
        if(on(protection)) context.issue("form-protection",main_part,"Protected section forms");
        else context.issue("disabled-form-protection",main_part,"Inactive section form protection normalized",DocxIssueKind::information);
    }
    known(source, "pgSz pgMar cols docGrid type titlePg footnotePr endnotePr headerReference footerReference pgNumType formProt", context, main_part);
    validate_page(state.page);
}
std::string Writer::style_key(StyleId id) const {
    return "Turjan" + std::to_string(id);
}
// Export bookmarks at source boundaries, splitting only run markup, never UTF-8
// text. A style difference is direct formatting; unchanged properties inherit.
void Writer::paragraph(Node parent, const Paragraph &p) {
    context.check();
    if (std::any_of(p.text.begin(), p.text.end(),
                    [](unsigned char c) { return c < 32 && c != '\t' && c != '\n' && c != '\f'; }) ||
        p.text.find("\xef\xbf\xbe") != std::string::npos || p.text.find("\xef\xbf\xbf") != std::string::npos)
        context.issue("xml-text-control", context.part, "Canonical text contains characters outside XML 1.0");
    auto node = add(parent, "p"), properties = add(node, "pPr");
    if (p.style_definition)
        value(properties, "pStyle", style_key(p.style_definition));
    auto layout = p.style.layout;
    if (p.page_break_override)
        layout.page_break_before = *p.page_break_override;
    auto layout_properties = layout_patch(layout);
    const auto inherited_layout = p.style_definition ? resolve_named_style(*state, p.style_definition).layout : ParagraphLayout{};
    // Preserve unrelated package bytes, but emit explicit false when it cancels
    // inherited true (and explicit body when overriding a heading outline).
    if(layout.outline_level == inherited_layout.outline_level) layout_properties.outline_level.reset();
    if(layout.contextual_spacing == inherited_layout.contextual_spacing) layout_properties.contextual_spacing.reset();
    if(layout.auto_space_dn!=inherited_layout.auto_space_dn) layout_properties.auto_space_dn=layout.auto_space_dn;
    if(layout.baseline_alignment!=inherited_layout.baseline_alignment) layout_properties.baseline_alignment=layout.baseline_alignment;
    if(layout.suppress_auto_hyphens!=inherited_layout.suppress_auto_hyphens) layout_properties.suppress_auto_hyphens=layout.suppress_auto_hyphens;
    if(layout.auto_before!=inherited_layout.auto_before) layout_properties.auto_before=layout.auto_before;
    if(layout.auto_after!=inherited_layout.auto_after) layout_properties.auto_after=layout.auto_after;
    if(layout.background!=inherited_layout.background) layout_properties.background=layout.background;
    write_layout(properties, layout_properties, inherited_layout.tabs,inherited_layout.aligned_tabs);
    if(p.list || named_style_list(*state,p.style_definition)) {
        Node before;
        for(auto n:properties.children()) if(is_word(n,"tabs") || is_word(n,"spacing") || is_word(n,"ind") || is_word(n,"jc") || is_word(n,"outlineLvl")) {before=n;break;}
        auto num=before ? properties.insert_child_before("w:numPr",before) : add(properties,"numPr");
        if(p.list) {const auto& list=find_list(*state,p.list);value(num,"ilvl",list.level);value(num,"numId",static_cast<std::int64_t>(list.root ? list.root : list.id));}
        else value(num,"numId",0); // Cancel inherited numbering without detaching the paragraph style.
    }
    write_character(add(properties, "rPr"), character_patch(p.style.character), CharacterStyle{}, false,
                    context);
    if(p.section_end) section(properties,*p.section_end);
    const auto base =
        p.style_definition ? resolve_named_style(*state, p.style_definition).character : CharacterStyle{};
    const auto& owner=find_story(*state,paragraph_story(*state,p.id));
    if((owner.kind==StoryKind::footnote || owner.kind==StoryKind::endnote) && owner.blocks.front().id==p.id) {
        const auto& object=find_object(*state,owner.owner);auto marker=object.note_marker;
        if(!marker) {auto style=p.style.character;style.script=ScriptPosition::superscript;marker=NoteMarker{style,true};}
        auto run=add(node,"r");write_character(add(run,"rPr"),difference(marker->style,base),base,false,context);
        add(run,owner.kind==StoryKind::endnote ? "endnoteRef" : "footnoteRef");
        if(marker->gap) {auto text=add(run,"t");text.append_attribute("xml:space")="preserve";text.text().set("\xc2\xa0");}
    }
    if(p.text.empty() && p.style.character.ligatures==LigatureMode::font_default && base.ligatures!=LigatureMode::font_default)
        context.issue("ligature-font-default",context.part,"A shaper-default override above an explicit ligature policy has no OOXML value");
    const std::vector<std::size_t> no_bookmarks;
    const std::vector<const AnchoredObject*> no_objects;
    const auto bookmark_group=paragraph_bookmarks.find(p.id);
    const auto objects_group=paragraph_objects.find(p.id);
    const auto& source_bookmarks=bookmark_group==paragraph_bookmarks.end() ? no_bookmarks : bookmark_group->second;
    const auto& source_objects=objects_group==paragraph_objects.end() ? no_objects : objects_group->second;
    std::set<std::size_t> points{0, p.text.size()};
    for(const auto& link:p.hyperlinks) {points.insert(link.first);points.insert(link.last);}
    for (const auto &span : p.characters) {
        points.insert(span.first);
        points.insert(span.last);
    }
    for(const auto index:source_bookmarks) {
        const auto& bookmark=state->bookmarks[index];
        for(const auto& at:{bookmark.range.first,bookmark.range.last}) if(at.position.paragraph==p.id) points.insert(at.position.byte_offset);
    }
    for(const auto* source:source_objects) if(source->inline_reference) {
        const auto& object=*source;
        const auto& at=state->bookmarks[bookmark_positions.at(object.anchor)].range.first.position;
        if(at.paragraph==p.id) {points.insert(at.byte_offset);points.insert(at.byte_offset+note_reference_character.size());}
    }
    for(const auto& field:state->fields) if(field.inline_value && field.at.position.paragraph==p.id) {points.insert(field.at.position.byte_offset);points.insert(field.at.position.byte_offset+note_reference_character.size());}
    for (auto position = points.begin(); position != points.end(); ++position) {
        index_boundary(node,{p.id,*position});
        for(const auto i:source_bookmarks) {
            const auto& b=state->bookmarks[i];
            if(generated_anchors.contains(b.id)) continue;
            if (b.range.first.position.paragraph == p.id && b.range.first.position.byte_offset == *position) {
                auto n = add(node, "bookmarkStart");
                set(n, "id", static_cast<std::int64_t>(i));
                set(n, "name", b.name);
            }
        }
        for(const auto i:source_bookmarks) {
            const auto& b=state->bookmarks[i];
            if(generated_anchors.contains(b.id)) continue;
            if (b.range.last.position.paragraph == p.id && b.range.last.position.byte_offset == *position)
                set(add(node, "bookmarkEnd"), "id", static_cast<std::int64_t>(i));
        }
        for(const auto* object:source_objects) {
            const auto at=state->bookmarks[bookmark_positions.at(object->anchor)].range.first.position;
            if(at.byte_offset!=*position) continue;
            if(object->kind==AnchoredKind::text_box) text_frame(node,*object);
            else if(object->kind==AnchoredKind::image && !object->inline_reference) picture(add(node,"r"),*object);
        }
        const auto next = std::next(position);
        if (next == points.end() || *next == *position)
            continue;
        auto run_parent=node;
        if(const auto* link=hyperlink_at(p,*position)) {
            run_parent=add(node,"hyperlink");
            if(link->target.front()=='#') set(run_parent,"anchor",std::string_view(link->target).substr(1));
            else {
                auto& links=hyperlink_ids[context.part];
                auto at=links.try_emplace(link->target,"rId"+std::to_string(links.size()+3)).first;
                run_parent.append_attribute("r:id")=at->second.c_str();
            }
            if(!link->tooltip.empty()) set(run_parent,"tooltip",link->tooltip);
        }
        auto run = add(run_parent, "r");
        const auto patch = difference(character_style_at(p, *position), base);
        auto rpr = add(run, "rPr");
        write_character(rpr, patch, base, false, context);
        if (!rpr.first_child())
            run.remove_child(rpr);
        const AnchoredObject* note=nullptr;
        for(const auto* object:source_objects) if(object->inline_reference && (object->kind==AnchoredKind::footnote || object->kind==AnchoredKind::endnote) && state->bookmarks[bookmark_positions.at(object->anchor)].range.first.position.byte_offset==*position) {note=object;break;}
        if(note && note_ids.contains(note->id)) {
            set(add(run,note->kind==AnchoredKind::endnote ? "endnoteReference" : "footnoteReference"),"id",note_ids.at(note->id));
            continue;
        }
        const auto field=std::find_if(state->fields.begin(),state->fields.end(),[&](const auto& f) {return f.inline_value && f.at.position.paragraph==p.id && f.at.position.byte_offset==*position;});
        if(field!=state->fields.end()) {
            if(field->control || field->date) {
                Node content;
                if(field->control) {content=write_control(run_parent,*field->control);run_parent.insert_move_before(content.parent(),run);}
                else {auto control=run_parent.insert_child_before("w:sdt",run),control_properties=add(control,"sdtPr");value(control_properties,"id",static_cast<std::int64_t>(field->id));content=add(control,"sdtContent");}
                if(field->date) {
                    auto date=add(child(content.parent(),"sdtPr"),"date");set(date,"fullDate",field->date->iso);value(date,"dateFormat",field->date->format);value(date,"lid",field->date->language);value(date,"storeMappedDataAs",field->date->mapping);value(date,"calendar",field->date->calendar);
                }
                content.append_move(run);
            } else {auto simple=run_parent.insert_child_before("w:fldSimple",run);set(simple,"instr",field->instruction);simple.append_move(run);}
            auto text=add(run,"t");text.append_attribute("xml:space")="preserve";const auto current=evaluate_field(*state,field->id);text.text().set((current.status==FieldStatus::resolved ? current.text : field->cached).c_str());continue;
        }
        bool equation=false;
        for(const auto* object:source_objects) if(object->kind==AnchoredKind::math && state->bookmarks[bookmark_positions.at(object->anchor)].range.first.position.byte_offset==*position) {
            run_parent.remove_child(run);math(run_parent,*object,character_style_at(p,*position));equation=true;break;
        }
        if(equation) continue;
        bool image=false;
        for(const auto* object:source_objects) if(object->kind==AnchoredKind::image && object->inline_reference && state->bookmarks[bookmark_positions.at(object->anchor)].range.first.position.byte_offset==*position) {
            picture(run,*object);image=true;break;
        }
        if(image) continue;
        auto segment = std::string_view(p.text).substr(*position, *next - *position);
        std::size_t start = 0;
        for (std::size_t i = 0; i <= segment.size(); ++i)
            if (i == segment.size() || segment[i] == '\t' || segment[i] == '\n' || segment[i] == '\f') {
                if (i > start) {
                    auto text = add(run, "t");
                    text.append_attribute("xml:space") = "preserve";
                    text.text().set(std::string(segment.substr(start, i - start)).c_str());
                }
                if (i < segment.size()) {
                    auto control=add(run, segment[i] == '\t' ? "tab" : "br");
                    if(segment[i]=='\f') set(control,"type","page");
                }
                start = i + 1;
            }
    }
}
// Serialize only the owning story, adding a required Word cell tail explicitly.
void Writer::story(Node parent, StoryId owner, Twips available, std::size_t depth) {
    if (depth > 16)
        throw std::invalid_argument("DOCX table nesting exceeds 16 levels");
    const auto &source = find_story(*state, owner);
    for (const auto &block : source.blocks) {
        context.check();
        if (block.kind == BlockKind::paragraph)
            paragraph(parent, find_paragraph(*state, block.id));
        else
            table(parent, find_table(*state, block.id), available, depth);
    }
    if (owner != body_story && (source.blocks.empty() || source.blocks.back().kind == BlockKind::table)) {
        auto p = add(parent, "p"), pr = add(p, "pPr");
        auto spacing = add(pr, "spacing");
        set(spacing, "after", 0);
        set(spacing, "line", 1);
        set(spacing, "lineRule", "exact");
        context.issue("required-cell-tail", context.part,
                      "Word requires a trailing cell paragraph; an empty minimal tail was added",
                      DocxIssueKind::information);
    }
}
// Paragraph style links use package-local IDs; basic table style definitions
// allow Word to localize their identities on a later save.
pugi::xml_document Writer::styles() {
    pugi::xml_document document;
    auto root = document.append_child("w:styles");
    root.append_attribute("xmlns:w") = word;
    auto defaults = add(root, "docDefaults");
    write_character(add(add(defaults, "rPrDefault"), "rPr"), character_patch(CharacterStyle{}),
                    CharacterStyle{}, false, context);
    auto default_layout = layout_patch(ParagraphLayout{});
    // Body outline 9 is already the OOXML default. Do not change unrelated
    // package bytes or invalidate retained source-hashed Word captures.
    default_layout.outline_level.reset();
    default_layout.contextual_spacing.reset();
    write_layout(add(add(defaults, "pPrDefault"), "pPr"), default_layout);
    auto normal = add(root, "style");
    set(normal, "type", "table");
    set(normal, "styleId", "TableNormal");
    set(normal, "default", 1);
    value(normal, "name", "Normal Table");
    auto grid = add(root, "style");
    set(grid, "type", "table");
    set(grid, "styleId", "TableGrid");
    value(grid, "name", "Table Grid");
    value(grid, "basedOn", "TableNormal");
    auto borders = add(add(grid, "tblPr"), "tblBorders");
    for (const auto *side : {"top", "left", "bottom", "right", "insideH", "insideV"}) {
        auto border = add(borders, side);
        set(border, "val", "single");
        set(border, "sz", 4);
        set(border, "color", "auto");
    }
    for (const auto &s : state->styles) {
        context.check();
        auto node = add(root, "style");
        set(node, "type", "paragraph");
        set(node, "styleId", style_key(s.id));
        value(node, "name", s.name);
        if (s.based_on)
            value(node, "basedOn", style_key(s.based_on));
        if (s.next)
            value(node, "next", style_key(s.next));

        write_layout(child(node,"pPr") ? child(node,"pPr") : add(node,"pPr"), s.layout,
                     s.based_on ? resolve_named_style(*state, s.based_on).layout.tabs : std::vector<Twips>{},
                     s.based_on ? resolve_named_style(*state,s.based_on).layout.aligned_tabs : std::vector<AlignedTab>{});
        if(s.list) {
            auto props=child(node,"pPr");Node before;
            for(auto n:props.children()) if(!is_word(n,"keepNext") && !is_word(n,"keepLines") && !is_word(n,"pageBreakBefore") && !is_word(n,"widowControl")) {before=n;break;}
            auto num=before ? props.insert_child_before("w:numPr",before) : add(props,"numPr");
            if(*s.list) {const auto& list=find_list(*state,*s.list);value(num,"ilvl",list.level);value(num,"numId",static_cast<std::int64_t>(list.root ? list.root : list.id));}
            else value(num,"numId",0);
        }
        const auto base = s.based_on ? resolve_named_style(*state, s.based_on).character : CharacterStyle{};
        write_character(add(node, "rPr"), s.character, base, false, context);
    }
    return document;
}
// Only the compatibility mode is interpreted here. Other layout settings remain
// outside this profile; a settings part must not imply general settings support.
void Reader::read_settings() {
    const auto part = related(parts, main_part, "settings");
    if (part.empty()) return;
    const auto document = xml(parts.at(part));
    const auto root = document.document_element();
    if (!is_word(root, "settings")) throw std::invalid_argument("Invalid DOCX settings root");
    note_properties(root,part);
    state.mirror_margins=child(root,"mirrorMargins") && on(child(root,"mirrorMargins"));
    state.auto_hyphenation=child(root,"autoHyphenation") && on(child(root,"autoHyphenation"));
    if(state.auto_hyphenation) context.issue("automatic-hyphenation-policy",part,"Automatic hyphenation retained; dictionary break selection is not yet implemented",DocxIssueKind::information);
    previous_section.even_and_odd=child(root,"evenAndOddHeaders") && on(child(root,"evenAndOddHeaders"));
    bool found = false;
    for (auto node : child(root, "compat").children()) {
        // This legacy switch reverses contextual spacing inside cells. Until it
        // is canonical, require explicit loss approval instead of misrepresenting it.
        if (is_word(node, "allowSpaceOfSameStyleInTable") && on(node))
            context.issue("contextual-spacing-table-compatibility", part, "Allow same-style spacing in table cells");
        if (!is_word(node, "compatSetting") || attr(node, "name") != "compatibilityMode" ||
            attr(node, "uri") != "http://schemas.microsoft.com/office/word") continue;
        if (found) throw std::invalid_argument("Duplicate DOCX compatibility mode");
        compatibility_mode = integer(node, "val", 12);
        if (compatibility_mode < 0) throw std::invalid_argument("Negative DOCX compatibility mode");
        found = true;
    }
}
} // namespace turjan::docx

namespace turjan {
// Package relationships, not hardcoded filenames, identify the main document and
// style/theme parts. A complete validated result is published only on success.
DocxImportResult import_docx(std::span<const std::uint8_t> bytes, const DocxOptions &options,
                             std::stop_token stop) {
    docx::Reader reader;
    reader.context.options = options;
    reader.context.stop = stop;
    if (options.first_id) {
        if (options.first_id < 2 || options.first_id > std::numeric_limits<ObjectId>::max() - 2000000)
            throw std::invalid_argument("DOCX first identity is outside the supported range");
        reader.first = reader.next = options.first_id;
        reader.fixed_root = false;
    }
    reader.parts = docx::unpack(bytes, reader.context);
    reader.main_part = docx::related(reader.parts, {}, "officeDocument");
    if (reader.main_part.empty() || !reader.parts.contains("[Content_Types].xml"))
        throw std::invalid_argument("DOCX lacks its main package relationship/content types");
    const auto types = docx::xml(reader.parts.at("[Content_Types].xml"));
    std::optional<std::string> main_override,main_default;
    const auto dot=reader.main_part.rfind('.');
    auto extension=dot==reader.main_part.npos ? std::string{} : reader.main_part.substr(dot+1);
    for(auto& c:extension) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (docx::local(types.document_element().name()) != "Types" ||
        docx::uri(types.document_element(), types.document_element().name()) !=
            "http://schemas.openxmlformats.org/package/2006/content-types")
        throw std::invalid_argument("Invalid OPC content-types root");
    for (auto node : types.document_element().children()) {
        const auto type = std::string_view(node.attribute("ContentType").value());
        if (type.find("macroEnabled") != type.npos)
            throw std::invalid_argument("Macro-enabled OOXML is outside the DOCX profile");
        if(docx::uri(node,node.name())!="http://schemas.openxmlformats.org/package/2006/content-types") continue;
        if(docx::local(node.name())=="Override" && std::string_view(node.attribute("PartName").value())=="/"+reader.main_part) {
            if(main_override) throw std::invalid_argument("Duplicate main-part content type override");
            main_override=type;
        } else if(docx::local(node.name())=="Default") {
            auto candidate=std::string(node.attribute("Extension").value());
            for(auto& c:candidate) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if(candidate==extension) {
                if(main_default) throw std::invalid_argument("Duplicate main-part extension content type");
                main_default=type;
            }
        }
    }
    // OPC allows the main part's type through an extension Default. An explicit
    // Override wins, including an invalid one; never use Default to bypass it.
    const auto main_type=main_override ? *main_override : main_default.value_or("");
    if(main_type!="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml")
        throw std::invalid_argument("Invalid DOCX main content type");
    reader.context.part = reader.main_part;
    reader.state.stories.push_back({body_story, StoryKind::body, 0, {}});
    const auto custom=docx::related(reader.parts,"","custom-properties");
    if(!custom.empty()) {
        constexpr const char* ns="http://schemas.openxmlformats.org/officeDocument/2006/custom-properties";
        constexpr const char* vt="http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes";
        const auto metadata=docx::xml(reader.parts.at(custom));const auto root=metadata.document_element();
        if(docx::local(root.name())!="Properties" || docx::uri(root,root.name())!=ns) throw std::invalid_argument("Invalid custom properties root");
        for(auto property:root.children()) if(property.type()==pugi::node_element) {
            const std::string name=property.attribute("name").value();const auto value=property.first_child();
            if(docx::local(property.name())!="property" || docx::uri(property,property.name())!=ns || name.empty() || !value || value.next_sibling()) throw std::invalid_argument("Invalid custom property");
            if(docx::local(value.name())!="lpwstr" || docx::uri(value,value.name())!=vt) {reader.context.issue("custom-property-type",custom,"Non-string custom property");continue;}
            if(!reader.state.properties.emplace(name,value.text().as_string()).second) throw std::invalid_argument("Duplicate custom property name");
        }
    }
    reader.read_styles();
    reader.read_font_alternates();
    reader.read_settings();
    const auto document = docx::xml(reader.parts.at(reader.main_part));
    const auto root = document.document_element();
    if (!docx::is_word(root, "document"))
        throw std::invalid_argument("Invalid WordprocessingML main root");
    const auto body = docx::child(root, "body");
    if (!body)
        throw std::invalid_argument("DOCX has no body");
    for(auto p:body.children()) if(docx::child(docx::child(p,"pPr"),"sectPr")) reader.sectioned=true;
    reader.page(docx::child(body, "sectPr"));
    reader.read_notes();
    reader.story(body, body_story);
    reader.finish_sections(body);
    reader.read_note_bodies();
    if (!reader.root_paragraph)
        reader.paragraph({}, body_story);
    for (const auto &[key, source] : reader.bookmarks) {
        if (!source.ended)
            throw std::invalid_argument("Unclosed DOCX bookmark");
        if (paragraph_story(reader.state, source.first.position.paragraph) !=
            paragraph_story(reader.state, source.last.position.paragraph)) {
            reader.context.issue("cross-story-bookmark", reader.main_part, source.name);
            continue;
        }
        reader.state.bookmarks.push_back({reader.id(), source.name, {source.first, source.last}});
    }
    if(reader.pending_index) throw std::invalid_argument("Unclosed contents index");
    for(auto& field:reader.state.fields) if(reader.field_targets.contains(field.id)) {
        const auto& name=reader.field_targets.at(field.id);
        const auto target=std::find_if(reader.state.bookmarks.begin(),reader.state.bookmarks.end(),[&](const auto& b) {return b.name==name;});
        if(target==reader.state.bookmarks.end()) throw std::invalid_argument("Page reference target bookmark is absent");
        field.target=target->id;
    }
    // Generated ownership names must not collide with later source bookmarks.
    for(const auto& object:reader.state.objects) if(object.inline_reference) {
        auto at=std::find_if(reader.state.bookmarks.begin(),reader.state.bookmarks.end(),[&](const auto& b) {return b.id==object.anchor;});
        while(std::any_of(reader.state.bookmarks.begin(),reader.state.bookmarks.end(),[&](const auto& b) {return b.id!=at->id && b.name==at->name;})) at->name+='_';
    }
    reader.context.finish();
    Document validated({std::make_shared<const DocumentState>(std::move(reader.state)), reader.next});
    return {validated.checkpoint(), std::move(reader.context.issues)};
}
// Build document, styles, relationships and content-type parts from one snapshot,
// report unmapped model content, and reject before packing unless opted in.
DocxExportResult export_docx(Snapshot state, const DocxOptions &options, std::stop_token stop) {
    if (!state)
        throw std::invalid_argument("DOCX export requires a snapshot");
    validate_structure(*state);
    validate_page(state->page);
    docx::Writer writer;
    writer.context.options = options;
    writer.context.stop = stop;
    writer.state = state;
    writer.context.check();
    writer.prepare_notes();
    writer.prepare_positions();
    if (std::any_of(state->fields.begin(),state->fields.end(),[](const auto& field) {return !field.inline_value;}))
        writer.context.issue("inline-fields", "word/document.xml",
                             "Field instructions and cached values are not mapped yet");
    docx::Package parts;
    pugi::xml_document document;
    auto root = document.append_child("w:document");
    root.append_attribute("xmlns:w") = docx::word;
    auto body = docx::add(root, "body");
    writer.story(body, body_story, state->page.width - state->page.margin_left - state->page.margin_right);
    auto section = state->final_section ? docx::Node{} : docx::add(body, "sectPr");
    if(state->final_section) writer.section(body,*state->final_section);
    if(state->header!=body_story) {
        auto ref=docx::add(section,"headerReference");docx::set(ref,"type","default");ref.append_attribute("r:id")="rIdHeader";
    }
    if(state->first_header!=body_story) {auto ref=docx::add(section,"headerReference");docx::set(ref,"type","first");ref.append_attribute("r:id")="rIdFirstHeader";}
    auto size = docx::add(section, "pgSz");
    auto margins = docx::add(section, "pgMar");
    docx::set(size, "w", state->page.width);
    docx::set(size, "h", state->page.height);
    docx::set(margins, "left", state->page.margin_left);
    docx::set(margins, "right", state->page.margin_right);
    docx::set(margins, "top", state->page.margin_top);
    docx::set(margins, "bottom", state->page.margin_bottom);
    if(state->header!=body_story || state->first_header!=body_story) docx::set(margins,"header",state->header_distance);
    if(state->header!=body_story || state->first_header!=body_story || !writer.image_ids["word/document.xml"].empty() || !writer.hyperlink_ids["word/document.xml"].empty()) if(!root.attribute("xmlns:r")) root.append_attribute("xmlns:r")="http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    if(state->different_first_header) docx::add(section,"titlePg");
    if(section) docx::write_columns(section,state->page.columns);
    parts["word/document.xml"] = docx::xml_bytes(document);
    parts["word/styles.xml"] = docx::xml_bytes(writer.styles());
    writer.write_notes(parts);
    writer.write_page_parts(parts);
    // Missing compatibilityMode defaults Word to the legacy 2007 table metrics.
    // Explicit modern mode matches the engine's containing-text measurement.
    pugi::xml_document settings;
    auto settings_root = settings.append_child("w:settings");
    settings_root.append_attribute("xmlns:w") = docx::word;
    writer.note_properties(settings_root);
    if(state->auto_hyphenation) docx::add(settings_root,"autoHyphenation");
    if(state->mirror_margins) docx::add(settings_root,"mirrorMargins");
    if(state->final_section && state->final_section->even_and_odd) docx::add(settings_root,"evenAndOddHeaders");
    auto mode = docx::add(docx::add(settings_root, "compat"), "compatSetting");
    docx::set(mode, "name", "compatibilityMode");
    docx::set(mode, "uri", "http://schemas.microsoft.com/office/word");
    docx::set(mode, "val", 15);
    parts["word/settings.xml"] = docx::xml_bytes(settings);
    if(!state->lists.empty()) parts["word/numbering.xml"]=docx::xml_bytes(writer.numbering());
    auto relationships = [&](std::string name, bool main) {
        pugi::xml_document doc;
        auto r = doc.append_child("Relationships");
        r.append_attribute("xmlns") = docx::rels;
        auto edge = r.append_child("Relationship");
        edge.append_attribute("Id") = "rId1";
        edge.append_attribute("Type") =
            main ? "http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"
                 : "http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles";
        edge.append_attribute("Target") = main ? "word/document.xml" : "styles.xml";
        if(main && !state->properties.empty()) {
            auto custom=r.append_child("Relationship");custom.append_attribute("Id")="rIdCustomProperties";
            custom.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/custom-properties";
            custom.append_attribute("Target")="docProps/custom.xml";
        }
        if (!main) {
            for(const auto& footer:state->stories) if(footer.kind==StoryKind::footer) {
                auto footer_edge=r.append_child("Relationship");footer_edge.append_attribute("Id")=("rIdFooter"+std::to_string(footer.id)).c_str();
                footer_edge.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer";
                footer_edge.append_attribute("Target")=("footer"+std::to_string(footer.id)+".xml").c_str();
            }
            for(const auto& part:state->stories) if(part.kind==StoryKind::header && part.id!=state->header && part.id!=state->first_header) {
                auto header_edge=r.append_child("Relationship");header_edge.append_attribute("Id")=("rIdHeader"+std::to_string(part.id)).c_str();
                header_edge.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header";
                header_edge.append_attribute("Target")=("header"+std::to_string(part.id)+".xml").c_str();
            }
            if(state->header!=body_story) {
                auto header=r.append_child("Relationship");header.append_attribute("Id")="rIdHeader";
                header.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header";
                header.append_attribute("Target")="header.xml";
            }
            if(state->first_header!=body_story) {
                auto header=r.append_child("Relationship");header.append_attribute("Id")="rIdFirstHeader";header.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header";header.append_attribute("Target")="firstHeader.xml";
            }
            if(!state->lists.empty()) {
                auto list=r.append_child("Relationship");list.append_attribute("Id")="rIdNumbering";
                list.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering";
                list.append_attribute("Target")="numbering.xml";
            }
            auto settings_edge = r.append_child("Relationship");
            settings_edge.append_attribute("Id") = "rId2";
            settings_edge.append_attribute("Type") = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings";
            settings_edge.append_attribute("Target") = "settings.xml";
            for(const auto* role:{"footnotes","endnotes"}) if(parts.contains("word/"+std::string(role)+".xml")) {
                auto note=r.append_child("Relationship");note.append_attribute("Id")=("rId"+std::string(role)).c_str();
                note.append_attribute("Type")=("http://schemas.openxmlformats.org/officeDocument/2006/relationships/"+std::string(role)).c_str();
                note.append_attribute("Target")=(std::string(role)+".xml").c_str();
            }
            for(const auto& [target,id]:writer.hyperlink_ids["word/document.xml"]) {
                auto link=r.append_child("Relationship");link.append_attribute("Id")=id.c_str();
                link.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink";
                link.append_attribute("Target")=target.c_str();link.append_attribute("TargetMode")="External";
            }
        }
        parts[std::move(name)] = docx::xml_bytes(doc);
    };
    relationships("_rels/.rels", true);
    relationships("word/_rels/document.xml.rels", false);
    writer.write_images(parts);
    writer.write_font_alternates(parts);
    pugi::xml_document types;
    auto t = types.append_child("Types");
    t.append_attribute("xmlns") = "http://schemas.openxmlformats.org/package/2006/content-types";
    auto extension = t.append_child("Default");
    extension.append_attribute("Extension") = "rels";
    extension.append_attribute("ContentType") = "application/vnd.openxmlformats-package.relationships+xml";
    extension = t.append_child("Default");
    extension.append_attribute("Extension") = "xml";
    extension.append_attribute("ContentType") = "application/xml";
    for (const auto *part : {"document", "styles"}) {
        auto n = t.append_child("Override");
        n.append_attribute("PartName") = ("/word/" + std::string(part) + ".xml").c_str();
        n.append_attribute("ContentType") =
            ("application/vnd.openxmlformats-officedocument.wordprocessingml." + std::string(part) +
             ".main+xml")
                .c_str();
    }
    // Styles use their own content type, without the document's 'main' suffix.
    t.last_child().attribute("ContentType") =
        "application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml";
    auto settings_type = t.append_child("Override");
    settings_type.append_attribute("PartName") = "/word/settings.xml";
    settings_type.append_attribute("ContentType") =
        "application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml";
    if(!state->lists.empty()) {
        auto list=t.append_child("Override");list.append_attribute("PartName")="/word/numbering.xml";
        list.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml";
    }
    for(const auto* role:{"footnotes","endnotes"}) if(parts.contains("word/"+std::string(role)+".xml")) {
        auto note=t.append_child("Override");note.append_attribute("PartName")=("/word/"+std::string(role)+".xml").c_str();
        note.append_attribute("ContentType")=("application/vnd.openxmlformats-officedocument.wordprocessingml."+std::string(role)+"+xml").c_str();
    }
    for(const auto& footer:state->stories) if(footer.kind==StoryKind::footer) {
        auto type=t.append_child("Override");type.append_attribute("PartName")=("/word/footer"+std::to_string(footer.id)+".xml").c_str();
        type.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml";
    }
    for(const auto& part:state->stories) if(part.kind==StoryKind::header && part.id!=state->header && part.id!=state->first_header) {
        auto type=t.append_child("Override");type.append_attribute("PartName")=("/word/header"+std::to_string(part.id)+".xml").c_str();
        type.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml";
    }
    if(state->header!=body_story) {
        auto type=t.append_child("Override");type.append_attribute("PartName")="/word/header.xml";
        type.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml";
    }
    if(state->first_header!=body_story) {
        auto type=t.append_child("Override");type.append_attribute("PartName")="/word/firstHeader.xml";type.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml";
    }
    if(std::any_of(writer.image_ids.begin(),writer.image_ids.end(),[](const auto& entry) {return !entry.second.empty();})) {
        auto type=t.append_child("Default");type.append_attribute("Extension")="png";type.append_attribute("ContentType")="image/png";
    }
    if(!state->font_alternates.empty()) {
        auto type=t.append_child("Override");type.append_attribute("PartName")="/word/fontTable.xml";
        type.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.wordprocessingml.fontTable+xml";
    }
    if(!state->properties.empty()) {
        pugi::xml_document custom;auto custom_root=custom.append_child("Properties");
        custom_root.append_attribute("xmlns")="http://schemas.openxmlformats.org/officeDocument/2006/custom-properties";
        custom_root.append_attribute("xmlns:vt")="http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes";int pid=2;
        for(const auto& [name,text]:state->properties) {
            auto property=custom_root.append_child("property");property.append_attribute("fmtid")="{D5CDD505-2E9C-101B-9397-08002B2CF9AE}";
            property.append_attribute("pid")=pid++;property.append_attribute("name")=name.c_str();property.append_child("vt:lpwstr").text().set(text.c_str());
        }
        parts["docProps/custom.xml"]=docx::xml_bytes(custom);auto type=t.append_child("Override");
        type.append_attribute("PartName")="/docProps/custom.xml";type.append_attribute("ContentType")="application/vnd.openxmlformats-officedocument.custom-properties+xml";
    }
    parts["[Content_Types].xml"] = docx::xml_bytes(types);
    writer.context.finish();
    auto result = docx::pack(parts, writer.context);
    return {std::move(result), std::move(writer.context.issues)};
}
} // namespace turjan
