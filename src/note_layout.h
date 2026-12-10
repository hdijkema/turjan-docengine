// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/notes.h"
#include "paragraph_spacing.h"
#include <unordered_map>

namespace turjan::detail {
// Per-layout derived reading order and marker inputs. All canonical stories and
// paragraph identities stay in state; values/pointers never escape this job.
struct NoteFlow {
    const DocumentState& state;
    std::vector<Block> blocks;
    std::vector<ParagraphSpacing> spacing;
    std::vector<StoryId> owners;
    std::size_t body_blocks;
    std::unordered_map<ParagraphId,std::vector<NoteLabel>> references;
    std::unordered_map<ParagraphId,NoteLabel> prefixes;
    // Validate the bounded managed endnote profile, then append note story blocks
    // in reference order. Reject footnotes, page counters, legacy and other objects.
    explicit NoteFlow(const DocumentState& document);
};
}
