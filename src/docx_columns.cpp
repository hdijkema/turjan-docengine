// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"

namespace turjan::docx {
// Read only equal-width columns. Do not silently flatten authored unequal widths,
// explicit column definitions or ambiguous boolean values into the default page.
TextColumns read_columns(Node section,Context& context) {
    TextColumns result;const auto node=child(section,"cols");if(!node) return result;
    auto flag=[&](const char* name,bool fallback) {
        const auto text=attr(node,name);if(text.empty()) return fallback;
        if(text=="1" || text=="true" || text=="on") return true;
        if(text=="0" || text=="false" || text=="off") return false;
        throw std::invalid_argument("Invalid text-column boolean");
    };
    const auto count=integer(node,"num",1);
    if(count<1 || count>12) throw std::invalid_argument("Text-column count outside 1..12");
    result.count=static_cast<std::uint8_t>(count);result.gap=integer(node,"space",720);result.separator=flag("sep",false);
    if(!flag("equalWidth",true) || child(node,"col")) context.issue("unequal-text-columns",context.part,"Explicit unequal column widths are outside this profile");
    known(node,"col",context,context.part);return result;
}
// Use standard section properties. Preserve even inactive single-column gap and
// separator settings; ordinary default single-column packages keep their bytes.
void write_columns(Node section,const TextColumns& columns) {
    if(columns==TextColumns{}) return;
    auto node=add(section,"cols");set(node,"num",columns.count);set(node,"space",columns.gap);
    if(columns.separator) set(node,"sep",1);
}
}
