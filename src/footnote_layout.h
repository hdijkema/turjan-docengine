// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "note_layout.h"
#include "turjan/layout.h"
#include <span>
#include <unordered_set>

namespace turjan::detail {
struct FootnoteLine { LineBox line;double before=0,after=0; };
struct FootnoteText {
    ObjectId note;
    std::vector<FootnoteLine> lines;
    std::vector<double> remaining;
    std::vector<std::size_t> paragraph_end;
};
struct FootnoteCursor { std::size_t note,line=0; };
struct FootnotePage {
    std::vector<FootnoteCursor> queue;
    std::vector<ObjectId> fresh;
    double reserved=0,minimum=0;
};
// One layout job's footer allocator. Text/glyphs are measured once by the shared
// paragraph engine. Trials copy only cursors/IDs, never glyph arrays or source.
class FootnoteFlow {
public:
    FootnoteFlow(const NoteFlow& notes,std::vector<FootnoteText> text,std::stop_token stop,double body_top);
    // After finish, update physical capacity for the next header variant.
    void begin_page(double top);
    FootnotePage trial() const { return page_; }
    bool references(std::span<const LineBox> lines) const;
    // Test an indivisible body unit before painting/advancing source. Failed
    // trials are discarded. Long notes freeze the available footer allocation.
    bool add(FootnotePage& page,std::span<const LineBox> lines,double body_end,double unit_height) const;
    void accept(FootnotePage page);
    double bottom(const FootnotePage& page) const;
    double bottom() const { return bottom(page_); }
    bool pending() const { return !page_.queue.empty(); }
    bool spills() const;
    // Consume whole note lines in source order, preserving feasible paragraph
    // keeps/widows. Place below text or at physical page bottom; retain source IDs.
    void finish(LayoutPage& output,double body_end);
private:
    const NoteFlow& notes_;
    std::vector<FootnoteText> text_;
    std::unordered_map<ObjectId,std::size_t> index_;
    std::unordered_set<ObjectId> seen_;
    FootnotePage page_;
    double top_,bottom_,height_,width_;
    std::stop_token stop_;
    double remaining(const FootnoteCursor& cursor) const;
    double minimum(const FootnoteCursor& cursor,double capacity) const;
};
}
