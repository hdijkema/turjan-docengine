// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace turjan::docx {
// Only decimal PAGEREF and its hyperlink/merge-format switches enter this
// projection profile. Relative/formatted results must not become plain numbers.
std::string page_reference_target(std::string_view instruction,Context& context) {
    std::istringstream input{std::string(instruction)};input.imbue(std::locale::classic());
    std::string command,target,option;input>>command>>std::quoted(target);
    if(command!="PAGEREF" || target.empty() || !input) throw std::invalid_argument("Invalid page-reference target");
    while(input>>option) {
        if(option=="\\h") continue;
        if(option=="\\*") {std::string format;if(input>>format && format=="MERGEFORMAT") continue;}
        context.issue("page-reference-switch",context.part,"Unsupported page-reference result switch");
    }
    return target;
}
// A contents result spans ordinary paragraphs, unlike a scalar field's atom.
// Keep its boundaries independent of nested scalar PAGEREF instructions.
void Reader::begin_index(std::string instruction,Position start,StoryId owner) {
    if(pending_index || owner!=body_story) throw std::invalid_argument("Nested or secondary-story contents index");
    pending_index=IndexSource{std::move(instruction),start,owner};
}
// Publish one owned, transformable bookmark range after the complete cached
// result has been read. No private source XML substitutes for editable content.
void Reader::end_index(Position last,StoryId owner) {
    if(!pending_index || pending_index->story!=owner) throw std::invalid_argument("Unbalanced contents index");
    const auto object=id(),extent=id();
    state.bookmarks.push_back({extent,"_TurjanContents"+std::to_string(object),{{pending_index->first,Affinity::before},{last,Affinity::after}}});
    state.indexes.push_back({object,extent,std::move(pending_index->instruction)});pending_index.reset();
}
// Complex Word field delimiters can span paragraphs; the cached paragraphs and
// their nested page-reference fields are emitted by the ordinary source writer.
void Writer::index_boundary(Node parent,Position at) {
    for(const auto& index:state->indexes) {
        const auto range=std::find_if(state->bookmarks.begin(),state->bookmarks.end(),[&](const auto& b) {return b.id==index.extent;});
        const auto first=range->range.first.position,last=range->range.last.position;
        if(first.paragraph==at.paragraph && first.byte_offset==at.byte_offset) {
            set(add(add(parent,"r"),"fldChar"),"fldCharType","begin");
            auto text=add(add(parent,"r"),"instrText");text.append_attribute("xml:space")="preserve";text.text().set(index.instruction.c_str());
            set(add(add(parent,"r"),"fldChar"),"fldCharType","separate");
        }
        if(last.paragraph==at.paragraph && last.byte_offset==at.byte_offset) set(add(add(parent,"r"),"fldChar"),"fldCharType","end");
    }
}
}
