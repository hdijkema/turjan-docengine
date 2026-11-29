// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"

namespace turjan {

enum class FieldStatus { resolved, needs_layout, missing_target };
struct FieldValue {
    FieldStatus status;
    std::string text;
};

// Physical page identifies placement; displayed numbering may restart per section
// or start at zero. A repeated header/footer field needs one occurrence per page.
struct PageOccurrence {
    std::uint64_t physical_page;
    std::uint64_t display_number;
};
struct BookmarkPage { BookmarkId bookmark; PageOccurrence occurrence; };
struct FieldLayout {
    std::uint64_t revision;
    std::uint64_t page_count;
    PageOccurrence occurrence;
    std::vector<BookmarkPage> bookmarks;
};

// goal: Resolve a semantic field without rewriting authored text, history or caches.
// pre: state comes from Document; layout, if supplied, belongs to that revision
//      and a caller-qualified layout/font profile. Physical pages are 1..count.
// result: REF returns authored plain text, joining paragraphs with LF. PAGE,
//         NUMPAGES and PAGEREF require context; missing targets stay explicit.
//         Stale layout throws RevisionConflict; invalid IDs/context throw.
// internals: Stable ID lookup, ordered bookmark extraction, then decimal value
//            projection from caller-supplied page occurrences; no pagination here.
FieldValue evaluate_field(const DocumentState& state, FieldId id,
                          const FieldLayout* layout = nullptr);

} // namespace turjan
