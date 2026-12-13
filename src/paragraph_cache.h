// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <unordered_map>
namespace turjan::detail {
struct NoteFlow;
struct ParagraphWrap;
// One worker/font generation mutates natural measurements, never placements.
// Published frozen maps share immutable payloads for owner-thread flow restart.
class ParagraphCache {
    struct Entry {
        std::shared_ptr<const Paragraph> owner;
        double origin,width;
        std::optional<CellOptions> cell;
        SharedVector<LineBox> lines;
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
    // Private candidate copies only: preserve exact detached shaping inputs.
    // The following begin still retires all changed/deleted owners normally.
    void admit_detached(Snapshot);
    void begin(Snapshot);
    std::optional<std::vector<LineBox>> get(const Paragraph&,double origin,double width,const CellOptions*,const NoteFlow*,const ParagraphWrap*,std::vector<LayoutIssue>&);
    // Immutable published view: shared line payloads, private lookup maps. Safe
    // for owner-thread reuse while the worker mutates its own cache generation.
    std::shared_ptr<const ParagraphCache> freeze() const;
    std::optional<std::vector<LineBox>> reuse(const Paragraph&,double origin,double width,const CellOptions*,const NoteFlow*,const ParagraphWrap*,std::vector<LayoutIssue>&) const;
    void put(const Paragraph&,double origin,double width,const CellOptions*,const NoteFlow*,const ParagraphWrap*,const std::vector<LineBox>&,std::span<const LayoutIssue>);
    std::size_t bytes() const noexcept {return bytes_;}
};
// Same complete paginator, explicit worker context. Public layout_document is
// the independent uncached reference; callers keep fonts/options fixed per cache.
LayoutResult layout_document_cached(Snapshot,const std::vector<FontBinding>&,const LayoutOptions&,std::stop_token,ParagraphCache&);
}
