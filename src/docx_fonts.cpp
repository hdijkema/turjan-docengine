// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
namespace turjan::docx {
// Alternative family names are authored fallback policy, not permission to load
// arbitrary resources. Font bytes/OS availability remain the host's responsibility.
void Reader::read_font_alternates() {
    const auto part=related(parts,main_part,"fontTable");if(part.empty()) return;
    const auto document=xml(parts.at(part));const auto root=document.document_element();
    if(!is_word(root,"fonts")) throw std::invalid_argument("Invalid font table root");
    std::set<std::string> seen;
    for(auto font:root.children()) if(font.type()==pugi::node_element) {
        if(!is_word(font,"font")) {context.issue("font-table-property",part,font.name());continue;}
        const auto family=attr(font,"name");
        if(family.empty() || !seen.insert(family).second) throw std::invalid_argument("Invalid or duplicate font family declaration");
        unsigned alternatives=0;
        for(auto node:font.children()) {
            if(is_word(node,"altName")) {
                if(++alternatives>1) throw std::invalid_argument("Duplicate alternate font family");
                const auto alternative=attr(node,"val");
                if(alternative.empty()) throw std::invalid_argument("Empty alternate font family");
                state.font_alternates.emplace(family,alternative);
                context.issue("font-alternative",part,"Document-specified alternative font family retained",DocxIssueKind::information);
            } else if(local(node.name()).starts_with("embed")) context.issue("embedded-font",part,"Embedded font resources require a later profile");
        }
    }
}
// Reconstruct a standard font table and part-local relationship. Nothing here
// embeds an installed font or substitutes the authored run's family name.
void Writer::write_font_alternates(Package& parts) {
    if(state->font_alternates.empty()) return;
    pugi::xml_document document;auto root=document.append_child("w:fonts");root.append_attribute("xmlns:w")=word;
    for(const auto& [family,alternative]:state->font_alternates) {
        auto font=add(root,"font");set(font,"name",family);value(font,"altName",alternative);
    }
    parts["word/fontTable.xml"]=xml_bytes(document);
    const auto name="word/_rels/document.xml.rels";auto relationships=xml(parts.at(name));
    auto edge=relationships.document_element().append_child("Relationship");edge.append_attribute("Id")="rIdFontAlternates";
    edge.append_attribute("Type")="http://schemas.openxmlformats.org/officeDocument/2006/relationships/fontTable";edge.append_attribute("Target")="fontTable.xml";
    parts[name]=xml_bytes(relationships);
}
}
