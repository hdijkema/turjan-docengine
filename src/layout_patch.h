// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <unordered_map>
namespace turjan::detail {
struct ParagraphLocations {
    std::shared_ptr<const LayoutFlow> flow;
    struct Segment {std::size_t page,first,count;};
    std::unordered_map<ParagraphId,std::vector<Segment>> paragraphs;
};
// Derived once from a complete result. Unsupported global flow dependencies
// return null; locations borrow no source/vector addresses across revisions.
std::shared_ptr<const ParagraphLocations> paragraph_locations(const LayoutResult&);
// Return a complete current-revision result only when fresh paragraph shaping
// proves that all physical flow boundaries remain unchanged. Otherwise null.
std::shared_ptr<const LayoutResult> patch_paragraph(const LayoutResult&,Snapshot,ParagraphId,
    const std::vector<FontBinding>&,const ParagraphLocations&);
}
