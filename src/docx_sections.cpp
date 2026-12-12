// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>

namespace turjan::docx {
namespace {
constexpr const char* relationships="http://schemas.openxmlformats.org/officeDocument/2006/relationships";
std::string identity(Node node) {
    for(auto a:node.attributes()) if(local(a.name())=="id" && uri(node,a.name(),true)==relationships) return a.value();
    return {};
}
}
// Resolve each local page part once. Published stories own their values; source
// nodes remain private and the caller's OPC context is restored after conversion.
StoryId Reader::page_part(Node ref,const char* role) {
    const auto key=identity(ref);if(key.empty()) throw std::invalid_argument("Page reference lacks relationship");
    const auto part=related(parts,main_part,role,key);if(part.empty()) throw std::invalid_argument("Missing page-part relationship");
    auto& cache=std::string_view(role)=="header" ? header_parts : footer_parts;
    if(cache.contains(part)) return cache.at(part);
    const auto types=xml(parts.at("[Content_Types].xml"));bool typed=false;
    const auto content_type="application/vnd.openxmlformats-officedocument.wordprocessingml."+std::string(role)+"+xml";
    for(auto entry:types.document_element().children()) if(std::string_view(entry.attribute("PartName").value())=="/"+part &&
        std::string_view(entry.attribute("ContentType").value())==content_type) typed=true;
    if(!typed) throw std::invalid_argument("Invalid page-part content type");
    const auto document=xml(parts.at(part));const bool header=std::string_view(role)=="header";
    if(!is_word(document.document_element(),header ? "hdr" : "ftr")) throw std::invalid_argument("Invalid page-part root");
    const auto owner=id();cache.emplace(part,owner);state.stories.push_back({owner,header ? StoryKind::header : StoryKind::footer,owner,{}});
    const auto old=context.part;context.part=part;story(document.document_element(),owner);context.part=old;return owner;
}
// Retain the historical single-section header representation for old consumers.
void Reader::read_header(Node source) {
    bool found[2]{};state.different_first_header=child(source,"titlePg") && on(child(source,"titlePg"));
    for(auto ref:source.children()) if(is_word(ref,"headerReference")) {
        const auto type=attr(ref,"type");if(type!="default" && type!="first") {context.issue("header-variant",main_part,"Even page header");continue;}
        const auto kind=type=="first" ? 1 : 0;if(found[kind]) throw std::invalid_argument("Duplicate header variant");found[kind]=true;
        (kind ? state.first_header : state.header)=page_part(ref,"header");
        state.header_distance=integer(child(source,"pgMar"),"header",720);
    }
}
// Resolve explicit footer bindings once per OPC part. Missing references inherit
// the preceding section, while an explicitly empty footer remains a real story.
SectionProperties Reader::section(Node source) {
    auto result=previous_section;result.page=state.page;
    const auto size=child(source,"pgSz"),margins=child(source,"pgMar");
    result.page.width=integer(size,"w",result.page.width);result.page.height=integer(size,"h",result.page.height);
    result.page.margin_top=integer(margins,"top",result.page.margin_top);result.page.margin_bottom=integer(margins,"bottom",result.page.margin_bottom);
    result.page.margin_left=integer(margins,"left",result.page.margin_left);result.page.margin_right=integer(margins,"right",result.page.margin_right);
    result.footer_distance=integer(margins,"footer",720);
    result.different_first_page=child(source,"titlePg") && on(child(source,"titlePg"));
    const auto kind=attr(child(source,"type"),"val","nextPage");
    if(kind=="nextPage") result.start=SectionProperties::Start::next_page;
    else if(kind=="continuous") result.start=SectionProperties::Start::continuous;
    else if(kind=="oddPage") result.start=SectionProperties::Start::odd_page;
    else if(kind=="evenPage") result.start=SectionProperties::Start::even_page;
    else context.issue("section-start",main_part,kind);

    result.page.columns=read_columns(source,context);
    result.page_start=integer(child(source,"pgNumType"),"start",0);
    if(auto number=child(source,"pgNumType")) if(attr(number,"fmt","decimal")!="decimal") context.issue("section-page-number",main_part,"Nondecimal page numbering");
    result.header_distance=integer(margins,"header",720);
    if(sectioned) {
        bool seen[3]{};
        for(auto ref:source.children()) if(is_word(ref,"headerReference")) {
            const auto type=attr(ref,"type");const auto index=type=="default" ? 0 : type=="first" ? 1 : type=="even" ? 2 : -1;
            if(index<0 || seen[index]) throw std::invalid_argument("Invalid or duplicate section header variant");seen[index]=true;
            (index==0 ? result.header : index==1 ? result.first_header : result.even_header)=page_part(ref,"header");
        }
    }
    bool seen[3]{};
    for(auto ref:source.children()) if(is_word(ref,"footerReference")) {
        const auto type=attr(ref,"type");const auto index=type=="default" ? 0 : type=="first" ? 1 : type=="even" ? 2 : -1;
        if(index<0 || seen[index]) throw std::invalid_argument("Invalid or duplicate section footer variant");seen[index]=true;
        (index==0 ? result.footer : index==1 ? result.first_footer : result.even_footer)=page_part(ref,"footer");
    }
    if(auto protection=child(source,"formProt")) {
        if(on(protection)) context.issue("form-protection",main_part,"Protected section forms");
        else context.issue("disabled-form-protection",main_part,"Inactive section form protection normalized",DocxIssueKind::information);
    }
    known(source,"pgSz pgMar cols docGrid type titlePg footnotePr endnotePr headerReference footerReference pgNumType formProt",context,main_part);
    validate_page(result.page);previous_section=result;return result;
}
// Keep the legacy graph unchanged for documents without footer/section metadata.
void Reader::finish_sections(Node body) {
    const auto tail=child(body,"sectPr");
    bool enabled=bool(child(tail,"footerReference"));
    enabled|=state.page.columns.count>1 && attr(child(tail,"type"),"val")=="continuous";
    for(const auto& p:state.paragraphs) enabled|=p->section_end.has_value();
    if(enabled) {
        state.final_section=section(tail);
    }
}
// Emit standard section boundaries, including inactive first/even bindings.
// Every binding is retained independently from the current display policy.
void Writer::section(Node parent,const SectionProperties& format) {
    auto node=add(parent,"sectPr");auto root=parent.root().first_child();
    if(!root.attribute("xmlns:r")) root.append_attribute("xmlns:r")=relationships;
    if(state->header!=body_story) {auto ref=add(node,"headerReference");set(ref,"type","default");ref.append_attribute("r:id")="rIdHeader";}
    if(state->first_header!=body_story) {auto ref=add(node,"headerReference");set(ref,"type","first");ref.append_attribute("r:id")="rIdFirstHeader";}
    for(const auto& [owner,type]:{std::pair{format.header,"default"},std::pair{format.first_header,"first"},std::pair{format.even_header,"even"}}) if(owner!=body_story) {
        auto ref=add(node,"headerReference");set(ref,"type",type);ref.append_attribute("r:id")=("rIdHeader"+std::to_string(owner)).c_str();
    }
    for(const auto& [owner,type]:{std::pair{format.footer,"default"},std::pair{format.first_footer,"first"},std::pair{format.even_footer,"even"}}) if(owner!=body_story) {
        auto ref=add(node,"footerReference");set(ref,"type",type);ref.append_attribute("r:id")=("rIdFooter"+std::to_string(owner)).c_str();
    }
    const char* starts[]{"nextPage","continuous","oddPage","evenPage"};value(node,"type",starts[static_cast<unsigned>(format.start)]);
    auto size=add(node,"pgSz");set(size,"w",format.page.width);set(size,"h",format.page.height);
    auto margins=add(node,"pgMar");set(margins,"top",format.page.margin_top);set(margins,"bottom",format.page.margin_bottom);
    set(margins,"left",format.page.margin_left);set(margins,"right",format.page.margin_right);set(margins,"footer",format.footer_distance);set(margins,"header",format.header_distance);
    if(format.page_start) {auto number=add(node,"pgNumType");set(number,"start",format.page_start);}
    if(format.different_first_page) add(node,"titlePg");
    write_columns(node,format.page.columns);
    if(state->header!=body_story || state->first_header!=body_story) set(margins,"header",state->header_distance);
}
// One shared page-part writer handles both header and footer resources. Local
// hyperlink/image relationships never borrow IDs from the main document part.
void Writer::write_page_parts(Package& parts) {
    const auto old=context.part;
    std::vector<std::pair<StoryId,std::string>> owners{{state->header,"header.xml"},{state->first_header,"firstHeader.xml"}};
    for(const auto& part:state->stories) {
        if(part.kind==StoryKind::footer) owners.push_back({part.id,"footer"+std::to_string(part.id)+".xml"});
        if(part.kind==StoryKind::header && part.id!=state->header && part.id!=state->first_header) owners.push_back({part.id,"header"+std::to_string(part.id)+".xml"});
    }
    for(const auto& [owner,filename]:owners) {
        if(owner==body_story) continue;context.part="word/"+filename;pugi::xml_document document;
        auto root=document.append_child(find_story(*state,owner).kind==StoryKind::footer ? "w:ftr" : "w:hdr");root.append_attribute("xmlns:w")=word;root.append_attribute("xmlns:r")=relationships;
        story(root,owner,state->page.width-state->page.margin_left-state->page.margin_right);parts[context.part]=xml_bytes(document);
        if(!hyperlink_ids[context.part].empty()) {
            pugi::xml_document rel;auto r=rel.append_child("Relationships");r.append_attribute("xmlns")=rels;
            for(const auto& [target,id]:hyperlink_ids[context.part]) {
                auto edge=r.append_child("Relationship");edge.append_attribute("Id")=id.c_str();edge.append_attribute("Type")=(std::string(relationships)+"/hyperlink").c_str();edge.append_attribute("Target")=target.c_str();edge.append_attribute("TargetMode")="External";
            }
            parts["word/_rels/"+filename+".rels"]=xml_bytes(rel);
        }
    }
    context.part=old;
}
}
