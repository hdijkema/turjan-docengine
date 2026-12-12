// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <unordered_map>
namespace turjan::detail {
struct NoteFlow;
struct ParagraphWrap;
// One worker/font generation owns natural measurements, never page placements.
class ParagraphCache {
    struct Entry {
        std::shared_ptr<const Paragraph> owner;
        double origin,width;
        std::optional<CellOptions> cell;
        std::vector<LineBox> lines;
        std::vector<LayoutIssue> issues;
        std::size_t bytes;
    };
    std::unordered_map<ParagraphId,std::shared_ptr<const Paragraph>> owners_;
    std::unordered_map<ParagraphId,Entry> entries_;
    std::unordered_multimap<std::size_t,ParagraphId> content_;
    std::size_t bytes_=0;
    bool eligible(const Paragraph&,const NoteFlow*,const ParagraphWrap*) const;
public:
    std::size_t hits=0,misses=0;
    void clear();
    void begin(Snapshot);
    std::optional<std::vector<LineBox>> get(const Paragraph&,double origin,double width,const CellOptions*,const NoteFlow*,const ParagraphWrap*,std::vector<LayoutIssue>&);
    void put(const Paragraph&,double origin,double width,const CellOptions*,const NoteFlow*,const ParagraphWrap*,const std::vector<LineBox>&,std::span<const LayoutIssue>);
    std::size_t bytes() const noexcept {return bytes_;}
};
// Same complete paginator, explicit worker context. Public layout_document is
// the independent uncached reference; callers keep fonts/options fixed per cache.
LayoutResult layout_document_cached(Snapshot,const std::vector<FontBinding>&,const LayoutOptions&,std::stop_token,ParagraphCache&);
}
