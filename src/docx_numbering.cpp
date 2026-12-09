// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>
namespace turjan::docx {
// Resolve only used level-zero definitions. Unused Word gallery levels do not
// make an ordinary decimal/bullet paragraph a hierarchical list.
ObjectId Reader::numbering(Node properties,ParagraphStyle& style) {
    const auto reference=child(properties,"numPr");if(!reference) return 0;
    known(reference,"ilvl numId",context,context.part);
    if(!child(reference,"numId")) {context.issue("style-numbering",context.part,"Numbering without an instance");return 0;}
    const auto source_id=number(attr(child(reference,"numId"),"val"));
    const auto key=std::to_string(source_id);if(source_id<0) throw std::invalid_argument("Negative numbering instance");
    if(!source_id) return 0;
    if(integer(child(reference,"ilvl"),"val",0)!=0) {context.issue("multilevel-numbering",context.part,"Numbering levels above zero");return 0;}
    const auto part=related(parts,main_part,"numbering");
    if(part.empty()) throw std::invalid_argument("Missing numbering part");
    if(!numbering_loaded) {
        numbering_xml=xml(parts.at(part));const auto root=numbering_xml.document_element();
        if(!is_word(root,"numbering")) throw std::invalid_argument("Invalid numbering root");
        for(auto node:root.children()) {
            if(is_word(node,"num")) {
                const auto k=std::to_string(number(attr(node,"numId")));if(number(k)<=0 || !numbering_instances.emplace(k,node).second) throw std::invalid_argument("Invalid/duplicate numbering instance");
            } else if(is_word(node,"abstractNum")) {
                const auto k=std::to_string(number(attr(node,"abstractNumId")));if(number(k)<0 || !numbering_abstract.emplace(k,node).second) throw std::invalid_argument("Invalid/duplicate abstract numbering");
            }
        }
        numbering_loaded=true;
    }
    const auto instance=numbering_instances.find(key);
    if(instance==numbering_instances.end()) throw std::invalid_argument("Missing numbering instance");
    const auto abstract=numbering_abstract.find(std::to_string(number(attr(child(instance->second,"abstractNumId"),"val"))));
    if(abstract==numbering_abstract.end()) throw std::invalid_argument("Missing abstract numbering definition");
    Node level;
    for(auto node:abstract->second.children()) if(is_word(node,"lvl") && integer(node,"ilvl",-1)==0) {
        if(level) throw std::invalid_argument("Duplicate numbering level");level=node;
    }
    if(!level) throw std::invalid_argument("Missing numbering level zero");
    // OOXML omission means zero, outside this positive-start profile. Never
    // silently change a source counter to one merely because UI lists use one.
    auto start=integer(child(level,"start"),"val",0);
    bool overridden=false;
    for(auto node:instance->second.children()) if(is_word(node,"lvlOverride") && integer(node,"ilvl",-1)==0) {
        if(overridden) throw std::invalid_argument("Duplicate level-zero numbering override");overridden=true;
        known(node,"startOverride lvl",context,part);
        if(child(node,"lvl")) {context.issue("numbering-level-override",part,"Full numbering level overrides");return 0;}
        start=integer(child(node,"startOverride"),"val",start);
    }
    style.layout=apply_layout(style.layout,read_layout(child(level,"pPr"),style.layout,context));
    if(const auto found=numbering_ids.find(key);found!=numbering_ids.end()) return found->second;
    const auto format=attr(child(level,"numFmt"),"val","decimal");
    auto pattern=attr(child(level,"lvlText"),"val");
    const auto suffix=attr(child(level,"suff"),"val","tab");
    if((format!="decimal" && format!="bullet") || suffix!="tab" || attr(child(level,"lvlJc"),"val","left")!="left" || start<1 || start>1000000000) {
        context.issue("numbering-format",part,"Only positive decimal/Unicode bullets with left labels and tab suffix are supported");return 0;
    }
    if(pattern.empty() || pattern.size()>64 || (format=="decimal" && (pattern.find("%1")==pattern.npos || pattern.find('%',pattern.find("%1")+2)!=pattern.npos))) {
        context.issue("numbering-pattern",part,"Unsupported numbering level text");return 0;
    }
    if(child(abstract->second,"styleLink") || child(abstract->second,"numStyleLink") || child(level,"pStyle")) context.issue("style-numbering",part,"Numbering linked to a paragraph style");
    known(level,"start numFmt lvlText lvlJc pPr rPr suff",context,part);
    const auto run=child(level,"rPr");known(run,"rFonts",context,part);
    const auto family=attr(child(run,"rFonts"),"ascii",attr(child(run,"rFonts"),"hAnsi"));
    if(format=="bullet" && family=="Symbol" && pattern=="\xef\x82\xb7") {
        pattern="\xe2\x80\xa2";
        context.issue("symbol-bullet-normalized",part,"Symbol round bullet represented by Unicode U+2022",DocxIssueKind::information);
    } else if(!family.empty() && family!=style.character.family) context.issue("numbering-font",part,"Separate numbering font");
    const auto identity=id();state.lists.push_back({identity,format=="decimal" ? ListKind::decimal : ListKind::bullet,static_cast<std::uint32_t>(start),pattern});
    numbering_ids.emplace(key,identity);return identity;
}
// Export independent single-level definitions. Resolved paragraph indentation is
// emitted in document pPr; labels and counters remain numbering.xml semantics.
pugi::xml_document Writer::numbering() {
    pugi::xml_document doc;auto root=doc.append_child("w:numbering");root.append_attribute("xmlns:w")=word;
    for(const auto& list:state->lists) {
        auto abstract=add(root,"abstractNum");set(abstract,"abstractNumId",static_cast<std::int64_t>(list.id));value(abstract,"multiLevelType","singleLevel");
        auto level=add(abstract,"lvl");set(level,"ilvl",0);value(level,"start",list.start);
        value(level,"numFmt",list.kind==ListKind::decimal ? "decimal" : "bullet");value(level,"lvlText",list.pattern);value(level,"lvlJc","left");value(level,"suff","tab");
        auto instance=add(root,"num");set(instance,"numId",static_cast<std::int64_t>(list.id));value(instance,"abstractNumId",static_cast<std::int64_t>(list.id));
    }
    return doc;
}
}
