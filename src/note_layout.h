// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/notes.h"
#include "paragraph_spacing.h"
#include <unordered_map>

namespace turjan::detail {
class ParagraphCache;
// Per-layout derived reading order and marker inputs. All canonical stories and
// paragraph identities stay in state; values/pointers never escape this job.
struct NoteFlow {
    const DocumentState& state;
    struct RestartBudget {std::size_t paragraphs=128,bytes=16384;};
    mutable std::optional<RestartBudget> restart_budget;
    mutable std::size_t measured_paragraphs=0; // Job-local natural shaping diagnostics.
    const ParagraphCache* retained_cache=nullptr; // Borrowed immutable published measurements.
    mutable std::size_t reused_paragraphs=0;
    ParagraphCache* cache=nullptr; // Borrowed from this one layout worker; no cross-thread mutation.
    std::vector<Block> blocks;
    std::vector<ParagraphSpacing> spacing;
    std::vector<StoryId> owners;
    std::size_t body_blocks;
    std::unordered_map<ParagraphId,std::vector<NoteLabel>> references;
    std::unordered_map<ParagraphId,NoteLabel> prefixes;
    std::vector<NoteLabel> footnotes;
    std::unordered_map<ParagraphId,std::vector<NoteLabel>> fields;
    std::unordered_map<FieldId,std::string> bookmark_fields; // Per-pass PAGEREF values; source caches are unchanged.
    std::unordered_map<ParagraphId,std::string> list_markers;
    // Resolve only derived display values for the current page; source is immutable.
    void field_context(std::uint64_t page,std::uint64_t count,std::uint64_t display=0);
    std::unordered_map<ParagraphId,std::unordered_map<std::size_t,const AnchoredObject*>> pictures;
    // Borrow one managed image from the immutable job input; no registry scan.
    const AnchoredObject* image_at(ParagraphId paragraph,std::size_t byte) const;
    // Validate managed notes/images; append endnote blocks in reference order and
    // retain footnote labels for page allocation. Reject unresolved/legacy objects.
    explicit NoteFlow(const DocumentState& document);
    // Restricted ordinary-flow restart: borrow already validated image topology.
    NoteFlow(const DocumentState& document,const std::unordered_map<ParagraphId,std::unordered_map<std::size_t,const AnchoredObject*>>& images);
};
}
