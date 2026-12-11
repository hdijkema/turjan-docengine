// SPDX-License-Identifier: LGPL-3.0-or-later
#include "field_layout.h"
#include "note_layout.h"

namespace turjan::detail {
// A narrow date/control cell can wrap its visible cache without splitting its
// canonical atom. Virtual text is job-local and never enters history or DOCX.
std::optional<std::vector<LineBox>> standalone_field_lines(const Paragraph& paragraph,
    const std::vector<FontBinding>& fonts,const LayoutOptions& options,double origin,double width,
    std::vector<LayoutIssue>& issues,std::stop_token stop,const CellOptions* cell,const NoteFlow* notes) {
    if(!notes || paragraph.list || paragraph.text!=note_reference_character) return {};
    const auto fields=notes->fields.find(paragraph.id);
    if(fields==notes->fields.end() || fields->second.size()!=1) return {};
    const auto& value=fields->second.front();
    auto displayed=paragraph;displayed.text=value.text;displayed.characters.clear();displayed.hyperlinks.clear();displayed.style.character=value.reference_style;
    std::vector<LayoutIssue> display_issues;
    auto lines=paragraph_lines(displayed,fonts,options,origin,width,display_issues,stop,cell,nullptr);
    for(const auto& issue:display_issues) issues.push_back({issue.kind,{paragraph.id,0}});
    for(auto& line:lines) {
        line.first=0;line.last=note_reference_character.size();
        line.carets={{0,line.left},{note_reference_character.size(),line.left+line.width}};
        line.clusters={{0,note_reference_character.size(),line.left,line.left+line.width}};
        for(auto& run:line.runs) {run.first=0;run.generated=true;}
    }
    return lines;
}
}
