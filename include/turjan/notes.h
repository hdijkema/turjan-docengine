// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
namespace turjan {

enum class NoteLabelStatus { resolved, needs_layout, unsupported_story };
struct NoteLabel {
    ObjectId note;
    AnchoredKind kind;
    Position at;
    NoteLabelStatus status;
    std::uint64_t number=0;
    std::string text;
    CharacterStyle reference_style;
};
struct NoteOccurrence { ObjectId note; std::uint64_t page; };
struct NoteLayout {
    std::uint64_t revision;
    std::uint64_t page_count;
    std::vector<NoteOccurrence> occurrences; // Primary reference occurrence per managed note.
};

// Validate the current decimal/Roman, positive 1..65535 start and placement profile.
// No state mutation; invalid values throw invalid_argument.
void validate_note_settings(const NoteSettings& settings);
// Borrowed exact source-slot hit; null for ordinary/literal text. Unknown paragraph
// or an outside offset throws out_of_range. Lifetime follows the immutable state.
const AnchoredObject* note_reference_at(const DocumentState& state,Position at);
// Resolve a reference's leading note paragraph, or any note paragraph's parent
// reference. Both atom sides work; ordinary text returns nullopt. No mutation,
// retained pointer or GUI state. Invalid source offsets throw out_of_range.
std::optional<Position> note_navigation_target(const DocumentState& state,Position at);
// goal: Derive note labels and resolved reference appearance without editing text.
// pre: Valid immutable state; optional layout belongs to that exact revision.
// result: Owned values in body/nested-table source order; independent foot/end
//         counters. Incomplete context leaves that kind's page labels unresolved;
//         secondary-story notes
//         remain explicitly unsupported. Legacy unmarked attachments are excluded.
// internals: Group anchors by paragraph, traverse ordered blocks, project decimal/
//            Roman labels. each_section uses the model's single canonical section.
//            Stale context throws RevisionConflict; invalid/duplicate IDs/pages throw.
std::vector<NoteLabel> note_labels(const DocumentState& state,const NoteLayout* layout=nullptr);
}
