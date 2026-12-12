// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <unordered_map>
namespace turjan::detail {
struct NoteFlow;
struct FloatingPlacement {std::size_t page;double top;};
// Job-local square exclusions. first_byte allows a page continuation to reflow
// from its original source offset instead of retaining the previous page's width.
struct ParagraphWrap {
    double top=0;
    std::vector<LayoutRectangle> exclusions;
    std::size_t first_byte=0;
};
// Shared paragraph shaping/line-breaking primitive; immutable job inputs, final
// horizontal coordinates, caller-owned issue/output values. Throws on unsupported
// flow or cancellation. Body, cells and page stories use identical glyph geometry.
std::vector<LineBox> paragraph_lines(const Paragraph&,const std::vector<FontBinding>&,
    const LayoutOptions&,double origin,double width,std::vector<LayoutIssue>&,
    std::stop_token,const CellOptions* cell=nullptr,const NoteFlow* notes=nullptr,
    const ParagraphWrap* wrap=nullptr);
// Measure header reservation and optionally append its actual source lines.
// Does not paginate the body or change generated field state.
double header_story_lines(const DocumentState&,StoryId,std::vector<LineBox>&,
    const std::vector<FontBinding>&,const LayoutOptions&,std::vector<LayoutIssue>&,
    std::stop_token,const NoteFlow*,const SectionProperties* section=nullptr);
// Append final header/footer/frame occurrences after body pagination. All section
// pointers/placements borrow the exact result snapshot and live only for this job.
// Page-field projections change only NoteFlow scratch data, never canonical text.
void append_page_stories(LayoutResult&,const std::vector<const SectionProperties*>&,
    const std::unordered_map<ObjectId,FloatingPlacement>&,const std::vector<FontBinding>&,
    NoteFlow*,std::stop_token);
}
