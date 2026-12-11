// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <functional>

namespace turjan::docx {
// Convert only local scalar/cell controls. Their visible cache is authoritative;
// external bindings are not silently advertised as active synchronization.
ContentControl read_control(Node source,Context& context) {
    const auto properties=child(source,"sdtPr");ContentControl result;
    result.name=attr(child(properties,"alias"),"val");result.tag=attr(child(properties,"tag"),"val");
    result.word_id=integer(child(properties,"id"),"val");
    if(child(properties,"dataBinding")) context.issue("local-content-control",context.part,"External data binding detached; local value and control retained",DocxIssueKind::information);
    if(auto list=child(properties,"dropDownList")) {
        result.kind=ControlKind::dropdown;
        for(auto item:list.children()) if(is_word(item,"listItem")) result.items.push_back({attr(item,"displayText",attr(item,"value")),attr(item,"value")});
        known(list,"listItem",context,context.part);
    } else if(child(properties,"date")) result.kind=ControlKind::date;
    else if(!child(properties,"text")) context.issue("content-control-type",context.part,"Only text, date and dropdown controls are supported");
    known(properties,"alias tag id placeholder dataBinding text date dropDownList",context,context.part);
    validate_content_control(result);return result;
}
// Emit a self-contained local control. The caller supplies its ordinary cell or
// formatted scalar cache; stale external bindings are deliberately not recreated.
Node write_control(Node parent,const ContentControl& control) {
    auto node=add(parent,"sdt"),properties=add(node,"sdtPr");
    value(properties,"alias",control.name);value(properties,"tag",control.tag);value(properties,"id",control.word_id);
    if(control.kind==ControlKind::text) add(properties,"text");
    if(control.kind==ControlKind::dropdown) {
        auto list=add(properties,"dropDownList");
        for(const auto& item:control.items) {auto entry=add(list,"listItem");set(entry,"displayText",item.display);set(entry,"value",item.value);}
    }
    return add(node,"sdtContent");
}
// A cell-level SDT is a wrapper, not an omitted grid cell. Traverse only these
// explicit wrappers and keep their typed metadata attached to the owning cell.
std::vector<CellSource> row_cells(Node row,Context& context) {
    std::vector<CellSource> result;
    for(auto node:row.children()) {
        if(is_word(node,"tc")) result.push_back({node,{}});
        else if(is_word(node,"sdt")) {
            auto control=read_control(node,context);const auto content=child(node,"sdtContent");
            known(content,"tc",context,context.part);
            auto cell=child(content,"tc");if(!cell || cell.next_sibling()) throw std::invalid_argument("Cell control must own exactly one cell");
            if(control.kind!=ControlKind::text) context.issue("cell-content-control",context.part,"Only text cell controls are supported");
            result.push_back({cell,std::move(control)});
        }
    }
    return result;
}
}
