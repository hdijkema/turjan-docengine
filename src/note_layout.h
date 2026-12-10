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
    std::vector<NoteLabel> footnotes;
    // Validate managed notes, append endnote story blocks in reference order and
    // retain footnote labels for page allocation. Reject unresolved/legacy objects.
    explicit NoteFlow(const DocumentState& document);
};
}
