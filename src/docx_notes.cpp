// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "turjan/notes.h"
#include <algorithm>
namespace turjan::docx {
namespace {
const char* formats[]{"decimal","lowerRoman","upperRoman"};
const char* restarts[]{"continuous","eachSect","eachPage"};
}
// Resolve document defaults, then the current single section's overrides. Only
// the bounded canonical policy is admitted; unsupported values remain reported.
void Reader::note_properties(Node parent,std::string_view part) {
    bool foot=false,end=false;
    for(auto group:parent.children()) {
        const bool endnote=is_word(group,"endnotePr");
        if(!endnote && !is_word(group,"footnotePr")) continue;
        auto& seen=endnote ? end : foot;
        if(seen) throw std::invalid_argument("Duplicate DOCX note policy");
        seen=true;
        auto candidate=state.notes;
        for(auto a:group.attributes()) if(std::string_view(a.name())!="xmlns" && !std::string_view(a.name()).starts_with("xmlns:")) context.issue("note-property",std::string(part),a.name());
        auto& policy=endnote ? candidate.endnotes : candidate.footnotes;
        std::set<std::string> properties;
        std::set<std::int32_t> selected;bool selectors=false;
        for(auto node:group.children()) {
            if(!is_word(node,local(node.name()))) continue;
            const auto key=local(node.name());
            if(key=="footnote" || key=="endnote") {
                if(key!=(endnote ? "endnote" : "footnote")) throw std::invalid_argument("Wrong note selector kind");
                const auto identity=attr(node,"id");
                if(identity.empty() || !selected.insert(number(identity)).second) throw std::invalid_argument("Invalid/duplicate note template selector");
                selectors=true;continue;
            }
            if(key!="numFmt" && key!="numStart" && key!="numRestart" && key!="pos") continue;
            if(!properties.insert(key).second) throw std::invalid_argument("Duplicate DOCX note property");
            const auto v=attr(node,"val");
            if(v.empty()) throw std::invalid_argument("DOCX note property requires a namespaced value");
            unsigned values=0;
            for(auto a:node.attributes()) {
                if(std::string_view(a.name())=="xmlns" || std::string_view(a.name()).starts_with("xmlns:")) continue;
                if(local(a.name())=="val" && (uri(node,a.name(),true)==word || uri(node,a.name(),true)==strict_word) && ++values>1)
                    throw std::invalid_argument("Duplicate DOCX note value");
                if(local(a.name())!="val" || (uri(node,a.name(),true)!=word && uri(node,a.name(),true)!=strict_word))
                    context.issue("note-property",std::string(part),a.name());
            }
            known(node,"",context,part);
            if(key=="numFmt") {
                if(v=="decimal") policy.format=NoteNumberFormat::decimal;
                else if(v=="lowerRoman") policy.format=NoteNumberFormat::lower_roman;
                else if(v=="upperRoman") policy.format=NoteNumberFormat::upper_roman;
                else context.issue("note-format",std::string(part),v);
            } else if(key=="numStart") {
                const auto n=number(v);
                if(n<0 || n>65535) throw std::invalid_argument("DOCX note start is outside unsignedShort range");
                if(!n) context.issue("note-start",std::string(part),"Zero note starts are outside the current profile");
                else policy.start=static_cast<std::uint32_t>(n);
            } else if(key=="numRestart") {
                if(v=="continuous") policy.restart=NoteRestart::continuous;
                else if(v=="eachSect") policy.restart=NoteRestart::each_section;
                else if(v=="eachPage" && !endnote) policy.restart=NoteRestart::each_page;
                else context.issue("note-restart",std::string(part),v);
            } else if(endnote) {
                if(v=="sectEnd") candidate.endnote_placement=EndnotePlacement::section_end;
                else if(v=="docEnd") candidate.endnote_placement=EndnotePlacement::document_end;
                else context.issue("note-position",std::string(part),v);
            } else {
                if(v=="pageBottom") candidate.footnote_placement=FootnotePlacement::page_bottom;
                else if(v=="beneathText") candidate.footnote_placement=FootnotePlacement::beneath_text;
                else if(v=="sectEnd") {candidate.footnote_placement=FootnotePlacement::beneath_text;context.issue("note-position-alias",std::string(part),"Word maps footnote sectEnd to beneathText",DocxIssueKind::information);}
                else context.issue("note-position",std::string(part),v);
            }
        }
        known(group,"numFmt numStart numRestart pos footnote endnote",context,part);
        if(selectors) note_template_ids[endnote ? 1 : 0]=std::move(selected);
        validate_note_settings(candidate);state.notes=candidate;
    }
}
// Emit effective nondefault policy before compatibility settings. Ordinary
// packages keep their former bytes. Used kinds also identify their automatic
// rule templates, so Word receives complete document-wide note settings.
void Writer::note_properties(Node settings) {
    const NoteSettings defaults;
    auto group=[&](bool endnote) {
        const auto& policy=endnote ? state->notes.endnotes : state->notes.footnotes;
        const auto& base=endnote ? defaults.endnotes : defaults.footnotes;
        const bool placement=endnote ? state->notes.endnote_placement!=defaults.endnote_placement : state->notes.footnote_placement!=defaults.footnote_placement;
        bool used=false;
        for(const auto& object:state->objects) if(note_ids.contains(object.id) && (object.kind==AnchoredKind::endnote)==endnote) used=true;
        if(policy==base && !placement && !used) return;
        auto node=add(settings,endnote ? "endnotePr" : "footnotePr");
        if(placement) value(node,"pos",endnote ? "docEnd" : "beneathText");
        if(policy.format!=base.format) value(node,"numFmt",formats[static_cast<unsigned>(policy.format)]);
        if(policy.start!=1) value(node,"numStart",policy.start);
        if(policy.restart!=NoteRestart::continuous) {
            if(endnote && policy.restart==NoteRestart::each_page) context.issue("note-restart","word/settings.xml","Endnote each-page restart requires Word qualification");
            else value(node,"numRestart",restarts[static_cast<unsigned>(policy.restart)]);
        }
        if(used) for(int id:{-1,0}) set(add(node,endnote ? "endnote" : "footnote"),"id",id);
    };
    group(false);group(true);
}

namespace {
// Only the standard automatic Word rule templates are represented by current
// retained separator geometry. Custom text/formatting must remain a stated loss.
bool standard_separator(Node note,bool continuation) {
    std::vector<Node> paragraphs;for(auto p:note.children()) if(p.type()==pugi::node_element) paragraphs.push_back(p);
    if(paragraphs.size()!=1 || !is_word(paragraphs[0],"p")) return false;
    unsigned rules=0;
    for(auto node:paragraphs[0].children()) if(node.type()==pugi::node_element) {
        if(is_word(node,"pPr")) {
            for(auto p:node.children()) if(p.type()==pugi::node_element) {
                if(!is_word(p,"spacing")) return false;
                for(auto a:p.attributes()) {
                    const auto key=local(a.name());
                    if((uri(p,a.name(),true)!=word && uri(p,a.name(),true)!=strict_word) ||
                       !((key=="after" && std::string_view(a.value())=="0") ||
                         (key=="line" && std::string_view(a.value())=="240") ||
                         (key=="lineRule" && std::string_view(a.value())=="auto"))) return false;
                }
            }
        } else if(is_word(node,"r")) {
            for(auto r:node.children()) if(r.type()==pugi::node_element) {
                if(!is_word(r,continuation ? "continuationSeparator" : "separator") || r.first_attribute() || r.first_child()) return false;
                ++rules;
            }
        } else return false;
    }
    return rules==1;
}
}
// Index related parts privately before body conversion. OPC identities are not
// canonical object IDs; malformed/duplicate IDs reject even with loss approval.
void Reader::read_notes() {
    const auto types=xml(parts.at("[Content_Types].xml"));
    for(unsigned kind=0;kind<2;++kind) {
        const auto role=kind ? "endnotes" : "footnotes";
        auto& part=note_parts[kind];part=related(parts,main_part,role);if(part.empty()) continue;
        unsigned matched=0;
        for(auto n:types.document_element().children()) if(local(n.name())=="Override" && uri(n,n.name())=="http://schemas.openxmlformats.org/package/2006/content-types" && std::string_view(n.attribute("PartName").value())=="/"+part) {
            if(std::string_view(n.attribute("ContentType").value())!="application/vnd.openxmlformats-officedocument.wordprocessingml."+std::string(role)+"+xml")
                throw std::invalid_argument("Invalid note part content type");
            ++matched;
        }
        if(matched!=1) throw std::invalid_argument("Missing/duplicate note content type");
        note_xml[kind]=xml(parts.at(part));const auto root=note_xml[kind].document_element();
        if(!is_word(root,role)) throw std::invalid_argument("Invalid DOCX note part root");
        std::set<std::int32_t> ids;std::set<std::string> templates;
        for(auto node:root.children()) if(node.type()==pugi::node_element) {
            context.check();
            if(!is_word(node,kind ? "endnote" : "footnote")) {context.issue("note-part-feature",part,node.name());continue;}
            const auto identity=attr(node,"id");if(identity.empty()) throw std::invalid_argument("Note requires a namespaced identity");
            const auto id=number(identity);if(!ids.insert(id).second) throw std::invalid_argument("Duplicate DOCX note identity");
            std::set<std::string> attributes;
            for(auto a:node.attributes()) if((uri(node,a.name(),true)==word || uri(node,a.name(),true)==strict_word) && !attributes.insert(local(a.name())).second)
                throw std::invalid_argument("Duplicate expanded note attribute");
            for(auto a:node.attributes()) if(std::string_view(a.name())!="xmlns" && !std::string_view(a.name()).starts_with("xmlns:") &&
                ((uri(node,a.name(),true)!=word && uri(node,a.name(),true)!=strict_word) || (local(a.name())!="id" && local(a.name())!="type")))
                context.issue("note-property",part,a.name());
            const auto type=attr(node,"type","normal");
            if(type=="normal") {
                if(id<0) throw std::invalid_argument("Normal note identity cannot be negative");
                note_sources.emplace(std::make_pair(bool(kind),id),node);
            } else if(type=="separator" || type=="continuationSeparator") {
                note_separator_ids[kind].insert(id);
                if(!templates.insert(type).second) throw std::invalid_argument("Duplicate note separator template");
                if(!standard_separator(node,type=="continuationSeparator")) context.issue("note-separator",part,"Custom separator template");
            } else context.issue("note-separator",part,"Unsupported note template type");
        }
    }
}
// Create the same exclusive source atom/owned graph as Edit::insert_note. Note
// bodies are deferred until the current body paragraph has been published.
bool Reader::note_reference(Node node,Position at,StoryId owner) {
    const auto role=find_story(state,owner).kind;
    if(role!=StoryKind::body && role!=StoryKind::table_cell) throw std::invalid_argument("Note reference requires primary text");
    const bool endnote=is_word(node,"endnoteReference");const auto identity=attr(node,"id");
    if(identity.empty()) throw std::invalid_argument("Note reference requires a namespaced identity");
    const auto source=number(identity);const auto key=std::make_pair(endnote,source);
    if(source<0 || !note_sources.contains(key)) throw std::invalid_argument("Missing DOCX note reference target");
    if(active_note) throw std::invalid_argument("A note cannot contain another note reference");
    const auto custom=attr(node,"customMarkFollows");
    if(!custom.empty() && custom!="0" && custom!="false" && custom!="off") {
        if(custom!="1" && custom!="true" && custom!="on") throw std::invalid_argument("Invalid custom note mark boolean");
        context.issue("note-custom-mark",context.part,"Custom reference mark");return false;
    }
    std::set<std::string> attributes;
    for(auto a:node.attributes()) if((uri(node,a.name(),true)==word || uri(node,a.name(),true)==strict_word) && !attributes.insert(local(a.name())).second)
        throw std::invalid_argument("Duplicate expanded reference attribute");
    for(auto a:node.attributes()) if(std::string_view(a.name())!="xmlns" && !std::string_view(a.name()).starts_with("xmlns:") &&
        ((uri(node,a.name(),true)!=word && uri(node,a.name(),true)!=strict_word) || (local(a.name())!="id" && local(a.name())!="customMarkFollows"))) context.issue("note-property",context.part,a.name());
    known(node,"",context,context.part);
    if(!used_notes.insert(key).second) throw std::invalid_argument("DOCX note reference is reused");
    const auto object=id(),anchor=id(),story_id=id();
    auto name="_TurjanNote"+std::to_string(anchor);
    state.bookmarks.push_back({anchor,std::move(name),{{at,Affinity::after},{at,Affinity::after}}});
    state.stories.push_back({story_id,endnote ? StoryKind::endnote : StoryKind::footnote,object,{}});
    AnchoredObject note{object,endnote ? AnchoredKind::endnote : AnchoredKind::footnote,anchor,story_id,{}};note.inline_reference=true;
    state.objects.push_back(std::move(note));pending_notes.push_back({object,endnote,source});
    return true;
}
// Convert each used note once in its own part/relationship context. Shared run,
// style, bookmark and hyperlink readers preserve source text and appearance.
void Reader::read_note_bodies() {
    const auto old=context.part;
    for(const auto& pending:pending_notes) {
        active_note=pending.object;marker_seen=false;context.part=note_parts[pending.endnote ? 1 : 0];
        const auto owner=find_object(state,active_note).content;
        const auto source=note_sources.at({pending.endnote,pending.source});
        if(child(source,"tbl")) context.issue("note-table",context.part,"Tables inside notes require a later layout profile");
        story(source,owner);
        if(!marker_seen) context.issue("note-marker",context.part,"Missing leading automatic note marker");
    }
    active_note=0;context.part=old;
    for(unsigned kind=0;kind<2;++kind) if(std::any_of(pending_notes.begin(),pending_notes.end(),[&](const auto& n) {return n.endnote==bool(kind);}))
        for(auto id:note_template_ids[kind]) if(!note_separator_ids[kind].contains(id)) throw std::invalid_argument("Missing note separator selector target");
    for(const auto& [key,node]:note_sources) if(!used_notes.contains(key)) context.issue("unreferenced-note",note_parts[key.first ? 1 : 0],"Note body has no primary reference");
}
// Derive package-local IDs from canonical reference order. Legacy attachments
// and other anchored kinds retain strict unsupported reporting.
void Writer::prepare_notes() {
    std::int32_t counts[2]{};
    for(const auto& label:note_labels(*state)) {
        const auto& object=find_object(*state,label.note);
        if(label.status==NoteLabelStatus::unsupported_story) {context.issue("note-story",context.part,"Secondary-story note");continue;}
        const auto& story=find_story(*state,object.content);
        if(std::any_of(story.blocks.begin(),story.blocks.end(),[](const auto& b) {return b.kind!=BlockKind::paragraph;}))
            context.issue("note-table",context.part,"Tables inside notes require a later profile");
        note_ids.emplace(object.id,++counts[object.kind==AnchoredKind::endnote ? 1 : 0]);note_anchors.insert(object.anchor);
    }
    for(const auto& object:state->objects) if(!note_ids.contains(object.id) && !(object.kind==AnchoredKind::image && object.image && (object.inline_reference || (!object.geometry.relative_to_page && object.geometry.wrap==Wrap::none))) && !(object.kind==AnchoredKind::math && object.inline_reference && object.math) && !(object.kind==AnchoredKind::text_box && !object.next_frame)) context.issue("anchored-objects",context.part,"Unmapped anchored object or legacy note attachment");
}
// Export standard rule templates and original owned stories. Each note part owns
// its external hyperlink relationships; IDs/targets never leak to the main part.
void Writer::write_notes(Package& parts) {
    const auto old=context.part;
    for(unsigned kind=0;kind<2;++kind) {
        const auto role=kind ? "endnotes" : "footnotes";bool used=false;
        for(const auto& object:state->objects) if(note_ids.contains(object.id) && (object.kind==AnchoredKind::endnote)==bool(kind)) used=true;
        if(!used) continue;
        context.part="word/"+std::string(role)+".xml";
        pugi::xml_document document;auto root=document.append_child(("w:"+std::string(role)).c_str());root.append_attribute("xmlns:w")=word;
        for(int n=0;n<2;++n) {
            auto note=add(root,kind ? "endnote" : "footnote");set(note,"id",n-1);set(note,"type",n ? "continuationSeparator" : "separator");
            auto p=add(note,"p"),spacing=add(add(p,"pPr"),"spacing");set(spacing,"after",0);set(spacing,"line",240);set(spacing,"lineRule","auto");
            add(add(p,"r"),n ? "continuationSeparator" : "separator");
        }
        for(const auto& label:note_labels(*state)) if((label.kind==AnchoredKind::endnote)==bool(kind) && note_ids.contains(label.note)) {
            const auto& object=find_object(*state,label.note);auto note=add(root,kind ? "endnote" : "footnote");set(note,"id",note_ids.at(object.id));
            story(note,object.content,state->page.width-state->page.margin_left-state->page.margin_right);
        }
        const auto& links=hyperlink_ids[context.part];
        if(!links.empty()) {
            if(!root.attribute("xmlns:r")) root.append_attribute("xmlns:r")="http://schemas.openxmlformats.org/officeDocument/2006/relationships";
            pugi::xml_document rel;auto r=rel.append_child("Relationships");r.append_attribute("xmlns")=rels;
            for(const auto& [target,id]:links) {
                auto edge=r.append_child("Relationship");edge.append_attribute("Id")=id.c_str();edge.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink";
                edge.append_attribute("Target")=target.c_str();edge.append_attribute("TargetMode")="External";
            }
            parts["word/_rels/"+std::string(role)+".xml.rels"]=xml_bytes(rel);
        }
        parts[context.part]=xml_bytes(document);
    }
    context.part=old;
}
}
