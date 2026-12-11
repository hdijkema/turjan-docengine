// SPDX-License-Identifier: LGPL-3.0-or-later
#include "field_pagination.h"
#include <algorithm>

namespace turjan::detail {
// Page references use actual source positions and displayed section numbering.
// A wrapped line's shared boundary belongs to its earliest visible occurrence.
std::unordered_map<FieldId,std::string> bookmark_page_values(const LayoutResult& result) {
    std::unordered_map<FieldId,std::string> values;
    for(const auto& field:result.document->fields) if(field.kind==FieldKind::bookmark_page) {
        const auto bookmark=std::find_if(result.document->bookmarks.begin(),result.document->bookmarks.end(),[&](const auto& b) {return b.id==field.target;});
        if(bookmark==result.document->bookmarks.end()) throw std::invalid_argument("Page-reference bookmark is missing");
        const auto at=bookmark->range.first.position;
        for(const auto& page:result.pages) {
            if(std::any_of(page.lines.begin(),page.lines.end(),[&](const auto& line) {return line.paragraph==at.paragraph && line.first<=at.byte_offset && line.last>=at.byte_offset;})) {
                values.emplace(field.id,std::to_string(page.display_number));break;
            }
        }
        if(!values.contains(field.id)) throw std::invalid_argument("Page-reference target has no retained source geometry");
    }
    return values;
}
}
