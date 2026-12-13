// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/style.h"
#include "turjan/structure.h"
#include "turjan/shared_vector.h"
#include "turjan/paragraph_registry.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace turjan {
struct DocumentState;
namespace detail {
struct DocumentIndex;
struct RegistryPositions;
void index_document(const std::shared_ptr<DocumentState>&);
void index_text_document(const std::shared_ptr<DocumentState>&,const DocumentState&);
const RegistryPositions* document_index(const DocumentState&);
}
enum class CaseChange { upper, lower, toggle };

using ParagraphId = std::uint64_t;
using StyleId = std::uint64_t;

// Document-owned paragraph definition. key is a stable nontranslated host key;
// name is a unique UTF-8 display name. Zero base uses defaults; zero next keeps
// this style. Optional font/layout properties inherit; cycles/missing IDs reject.
struct NamedStyle {
    StyleId id = 0;
    std::string key, name;
    StyleId based_on = 0, next = 0;
    CharacterFormatPatch character;
    ParagraphLayoutPatch layout;
    std::optional<ObjectId> list; // Absent inherits; zero explicitly removes numbering.
    bool operator==(const NamedStyle&) const = default;
};

// Semantic half-open UTF-8 link range. Sorted, nonoverlapping and coalesced when
// adjacent targets/tooltips agree. Target is opaque data; the engine never opens it.
struct HyperlinkSpan {
    std::size_t first,last;
    std::string target,tooltip;
    bool operator==(const HyperlinkSpan&) const = default;
};

enum class ListKind { decimal, bullet };
// List counters stay separate from paragraph text/indents. Independent decimal
// patterns use %1; family levels may reference their ancestors. IDs share the namespace.
struct ListDefinition {
    ObjectId id;
    ListKind kind;
    std::uint32_t start=1;
    std::string pattern;
    ObjectId root=0; // Zero: independent historical list; otherwise a shared level-zero family.
    std::uint8_t level=0;
    std::optional<CharacterStyle> marker; // Explicit resolved numbering-run appearance.
    bool operator==(const ListDefinition&) const = default;
};

// Section properties belong to the terminating paragraph (or document tail).
// Bindings own independently editable footer stories; zero means absent. Physical
// page setup remains explicit, even when adjacent sections share the same size.
struct SectionProperties {
    PageSetup page;
    StoryId footer=body_story,first_footer=body_story,even_footer=body_story;
    Twips footer_distance=720;
    bool different_first_page=false,even_and_odd=false;
    enum class Start { next_page, continuous, odd_page, even_page } start=Start::next_page;
    std::uint32_t page_start=0; // Zero continues the preceding section's numbering.
    StoryId header=body_story,first_header=body_story,even_header=body_story;
    Twips header_distance=720;
    bool operator==(const SectionProperties&) const = default;
};

struct Paragraph {
    ParagraphId id;
    std::string text; // Valid UTF-8. LF is a soft line break; FF is an authored hard page break.
    ParagraphStyle style; // Paragraph layout and default character properties.
    std::vector<CharacterSpan> characters; // Direct overrides; empty preserves legacy defaults.
    StyleId style_definition = 0; // Zero is a legacy/unlinked resolved paragraph.
    std::optional<bool> page_break_override; // Explicit paragraph boundary independent of its style.
    std::vector<HyperlinkSpan> hyperlinks; // Independent of visible character formatting.
    ObjectId list=0; // Zero: ordinary text; otherwise a document-owned counter.
    std::optional<SectionProperties> section_end; // Body paragraph section boundary; split moves it to the trailing paragraph.
};

// goal: Resolve immutable character formatting without changing text or layout.
// pre: Valid paragraph; offset 0..text.size() (end resolves the preceding byte).
// result: Borrowed style or owned complete spans; empty text has no spans.
// internals: Overlay direct spans on paragraph defaults; queries never resolve fonts.
const CharacterStyle& character_style_at(const Paragraph& paragraph, std::size_t offset);
std::vector<CharacterSpan> character_spans(const Paragraph& paragraph);
void validate_character_spans(const Paragraph& paragraph);
// Borrowed half-open hit; end-of-text returns null. Throws for an outside offset.
const HyperlinkSpan* hyperlink_at(const Paragraph& paragraph,std::size_t offset);
// Strict recovered/imported spans: UTF-8 bounds, order, target and canonical merges.
void validate_hyperlink_spans(const Paragraph& paragraph);
CharacterStyle apply_character_patch(CharacterStyle style, const CharacterFormatPatch& patch);
// Complete resolved patch, including explicit automatic/none values. No mutation.
CharacterFormatPatch character_patch(const CharacterStyle& style);

struct Position {
    ParagraphId paragraph;
    std::size_t byte_offset; // UTF-8 boundary in the current transaction draft.
};

enum class Affinity { before, after };
struct Anchor {
    Position position;
    Affinity affinity = Affinity::after;
};
// Direction is retained: first may follow last (a backwards selection).
struct TextRange { Anchor first; Anchor last; };
// Contiguous owning-story blocks, inclusive. Table boundary blocks are selected
// whole; paragraph boundary byte offsets retain their authored partial range.
struct BlockSelection {
    StoryId story;
    std::size_t first,last;
    Position first_position,last_position;
};

using BookmarkId = std::uint64_t;
using FieldId = std::uint64_t;
struct Bookmark {
    BookmarkId id;
    std::string name; // Unique, case-sensitive UTF-8 label; no implicit normalization.
    TextRange range;
};
enum class FieldKind { bookmark_text, bookmark_page, page, num_pages, cached };
// Managed fields own one atomic source slot; display values are pure projections.
// Historical zero-width metadata fields remain distinct for recovery compatibility.
struct DateControl {
    std::string iso,format,language,calendar,mapping;
    bool operator==(const DateControl&) const = default;
};
struct Field {
    FieldId id;
    FieldKind kind;
    Anchor at;
    BookmarkId target = 0; // Required only for bookmark_text/bookmark_page.
    bool inline_value=false; // Owns one U+FFFC at at; legacy fields remain zero-width metadata.
    std::string instruction,cached; // Preserved Word instruction/result; never executed as code.
    std::string property; // Nonempty: named custom string property backing DOCPROPERTY.
    std::optional<DateControl> date; // A static date-picker value, not today's DATE field.
    std::optional<ContentControl> control; // Locally owned scalar control and choices.
};

// A multi-paragraph contents field owns an ordinary bookmarked result range.
// Result paragraphs remain editable; Word's instruction is retained as inert data.
struct ContentsIndex {
    ObjectId id;
    BookmarkId extent;
    std::string instruction;
};
struct DocumentState {
    std::uint64_t revision;
    PageSetup page;
    ParagraphRegistry paragraphs; // Shared reference blocks; stories own order.
    SharedVector<Bookmark> bookmarks;
    SharedVector<Field> fields;
    SharedVector<Story> stories;
    SharedVector<Table> tables;
    SharedVector<AnchoredObject> objects;
    SharedVector<NamedStyle> styles;
    SharedVector<ListDefinition> lists;
    NoteSettings notes;
    std::map<std::string,std::string> properties; // Custom UTF-8 string properties, stable across DOCX/recovery.
    StoryId first_header=body_story;
    bool different_first_header=false;
    StoryId header=body_story; // Zero: absent; otherwise one default repeating header story.
    Twips header_distance=720; // Physical distance from page top, independent of body margin.
    bool mirror_margins=false; // Even physical pages swap the authored inside/outside margins.
    std::optional<SectionProperties> final_section; // Absent retains the legacy single-section encoding.
    std::vector<ContentsIndex> indexes;
    std::map<std::string,std::string> font_alternates; // Authored family -> alternative; host resolves availability, never rewrites source fonts.
    bool auto_hyphenation=false; // Authored Word policy; dictionaries/automatic break selection are a separate layout capability.
private:
    std::shared_ptr<const detail::DocumentIndex> lookup_; // Derived publication-only state; copied drafts cannot use another owner's index.
    friend void detail::index_document(const std::shared_ptr<DocumentState>&);
    friend void detail::index_text_document(const std::shared_ptr<DocumentState>&,const DocumentState&);
    friend const detail::RegistryPositions* detail::document_index(const DocumentState&);
};

// Borrowed definition lives with state; resolved style is an owned value. Pure
// resolution follows validated base chains, applying only present properties.
const NamedStyle& find_named_style(const DocumentState& state, StyleId id);
// Resolve inherited list ownership; zero is unnumbered. Pure, same style-chain bounds.
ObjectId named_style_list(const DocumentState& state,StyleId id);
ParagraphStyle resolve_named_style(const DocumentState& state, StyleId id);

// Published state and all paragraph objects are immutable. A snapshot may outlive
// its Document and may be read concurrently without a widget, lock or event loop.
using Snapshot = std::shared_ptr<const DocumentState>;

// Borrowed definition; missing identities throw. Labels are derived, never text
// edits: body/nested cells share reading order, secondary roots count separately.
// Returned pairs own their UTF-8 strings and may outlive this immutable state.
const ListDefinition& find_list(const DocumentState& state,ObjectId id);
std::vector<std::pair<ParagraphId,std::string>> list_labels(const DocumentState& state);

struct DocumentCheckpoint { Snapshot state; ObjectId next_id; };

namespace detail {
struct RangeState;
struct Mutation {
    enum Kind { insert, erase, split, join, append, remove, text_transform, document_replacement } kind;
    ParagraphId paragraph;
    ParagraphId second;
    std::size_t offset;
    std::size_t count;
    // Immutable absolute UTF-8 scalar boundaries: before -> after, invertible.
    std::shared_ptr<const std::vector<std::pair<std::size_t,std::size_t>>> boundaries = {};
};
struct RangeRestore {
    std::weak_ptr<RangeState> range;
    TextRange before;
    TextRange after;
};
}

// goal: Retain a view selection across committed edits without owning Document.
// pre: Read on the creating thread; copying shares the same tracked selection.
// result: value() returns current endpoints, frozen after Document destruction.
// internals: Document weakly tracks RangeState and updates it before notifying.
class LiveRange {
public:
    TextRange value() const;
private:
    friend class Document;
    friend class TextEditor;
    // Validated command-driven selection change; keep history registration identity.
    void reposition(TextRange range);
    explicit LiveRange(std::shared_ptr<detail::RangeState> state);
    std::shared_ptr<detail::RangeState> state_;
};

// goal: Obtain user-navigation boundaries without splitting extended graphemes.
// pre: text is valid paragraph UTF-8 (NUL/CR are rejected).
// result: Sorted byte offsets, including zero and text.size(); empty text gives {0}.
// internals: utf8proc's stateful grapheme algorithm handles combining/ZWJ/RI state.
std::vector<std::size_t> grapheme_boundaries(std::string_view text);

// goal: Report the Unicode data version used for document segmentation.
// result: Borrowed static version string, safe across threads and document lifetimes.
// internals: Delegates to the pinned utf8proc Unicode data provider.
const char* unicode_version() noexcept;

class Document;

// An asynchronous proposal targeted an earlier snapshot. The action is not run;
// the host can regenerate/review it against current text rather than overwrite.
class RevisionConflict : public std::runtime_error {
public:
    RevisionConflict() : std::runtime_error("Document revision changed") {}
};

// goal: Modify a private transaction draft; never publish partial edits.
// pre: Used only inside Document::edit's action on the document's owner thread.
// result: Text/paragraph changes; invalid UTF-8, IDs or ranges throw.
// internals: Each changed paragraph is copied; untouched immutable paragraphs
//            stay shared with snapshots. IDs are allocated by the owning Document.
class Edit {
public:
    Edit(const Edit&) = delete;
    Edit& operator=(const Edit&) = delete;
    void insert(Position at, std::string_view text);
    void erase(ParagraphId paragraph, std::size_t first, std::size_t last);
    // Replace link metadata on a scalar-aligned half-open range; empty target
    // removes it. No text/appearance changes. Equal values are a no-op; invalid
    // bounds/UTF-8/control characters throw before publication. Owner-thread edit.
    void set_hyperlink(ParagraphId paragraph,std::size_t first,std::size_t last,
                       std::string target,std::string tooltip = {});
    // Allocate an independent counter; empty pattern chooses %1. or a round
    // bullet. start is 1..1,000,000,000. Invalid values throw before publication.
    ObjectId add_list(ListKind kind,std::uint32_t start=1,std::string pattern={});
    // Bind/unbind without rewriting text/format. Equal values are a no-op;
    // missing list/paragraph IDs reject. Split inherits; join keeps the first.
    void set_paragraph_list(ParagraphId paragraph,ObjectId list);
    // Unicode simple case on scalar-aligned text; preserve styles and map every
    // bookmark/field/live endpoint through an invertible byte-boundary map.
    // Invalid ranges/modes reject atomically; unchanged text is a no-op.
    void change_case(ParagraphId paragraph,std::size_t first,std::size_t last,CaseChange change);
    ParagraphId append_paragraph(std::string_view text);
    // Append to an existing story; the original overload appends to body_story.
    ParagraphId append_paragraph(StoryId story, std::string_view text);
    // Insert at an ordered story boundary. Stable IDs/history use the same maps
    // as append; a table-only replacement can create its surviving text paragraph.
    ParagraphId insert_paragraph(StoryId story,std::size_t before,std::string_view text);
    ParagraphId split_paragraph(Position at);
    void join_paragraphs(ParagraphId first, ParagraphId second);
    // Replace paragraph defaults/layout, retaining direct character values. Page
    // inputs remain separate; validation happens
    // before changing the draft. Equal values do not create a history entry.
    void set_style(ParagraphId paragraph, const ParagraphStyle& style);
    // Direct character formatting on scalar-aligned UTF-8 offsets; no text/range
    // transforms. Empty ranges are no-ops. The enclosing edit supplies atomic undo.
    void format_characters(ParagraphId paragraph, std::size_t first, std::size_t last, const CharacterFormatPatch& patch);
    void clear_character_styles(ParagraphId paragraph); // Preserve paragraph defaults/text/IDs.
    void set_page(const PageSetup& page);
    // Create/return an independently editable default or first-page header binding.
    // Owns a nonempty story; distance must leave positive page space. Atomic/undoable.
    StoryId ensure_header(Twips distance=720,bool first_page=false);
    // Insert one owned page/count/cached field atom; text edits remove it atomically.
    // Instructions are preserved data, never evaluated outside the declared kinds.
    FieldId insert_field(Position at,FieldKind kind,std::string instruction,std::string cached);
    // Replace a local control's displayed value without replacing its source atom,
    // identity, choices or formatting. Dropdown changes must match a display item;
    // dates require an explicit ISO value. Reject stale/foreign/noncontrol IDs.
    void set_control_value(FieldId id,std::string text,std::optional<std::string> iso_date={});
    // Set one UTF-8 custom string property. Empty values are retained; equal values
    // do not create a revision. Generated DOCPROPERTY values update on layout.
    void set_property(std::string name,std::string value);

    // Own one source atom and an immutable bounded expression; text editing removes
    // it atomically. set_math replaces semantics in the same Undo transaction.
    ObjectId insert_math(Position at,MathNode expression);
    void set_math(ObjectId object,MathNode expression);
    // Insert an owned image atom. Copy pixels before mutation; ordinary erase/Undo
    // remove/restore the atom and its attachment together. Dimensions are twips.
    ObjectId insert_image(Position at,const FrameGeometry& geometry,std::uint32_t width,
        std::uint32_t height,std::span<const std::uint8_t> rgba,
        std::string title={},std::string description={});
    // goal: Replace every story, style, page value and resource by a complete imported graph.
    // pre: Owner-thread edit. The checkpoint passes the same validation as Document(checkpoint)
    //      and every allocated identity (all except the fixed body story) is >= the document's
    //      current ID frontier, e.g. import_docx with DocxOptions::first_id = checkpoint().next_id.
    // post: A violated precondition or invalid graph throws and leaves the draft unchanged. The
    //       frontier advances to imported.next_id, so no earlier ID is ever reused.
    // result: One atomic history step; Undo restores the previous document exactly, including
    //         tracked selections. Every tracked range collapses to the start of the new body.
    // internals: Old paragraphs are reported as removed mutations; the validated copy becomes
    //            the draft. Immutable paragraphs and image pixels of the input are deep-copied.
    void replace_document(const DocumentCheckpoint& imported);
    // goal: Manage document-owned paragraph definitions and their actual usages.
    // pre: Owner-thread edit; unique nonempty UTF-8 name/key and existing base/next.
    // result: Atomic history; invalid definitions/cycles publish nothing. Updating
    //         recomputes inherited definitions and linked non-direct property groups.
    //         Direct character spans remain full resolved overrides. Removal rejects
    //         references from other definitions and detaches usages preserving ink.
    // internals: Shared ID allocator, COW paragraph caches and optional definition
    //            properties; no GUI/fonts/storage. apply clears direct spans and keeps
    //            an explicit page break. Zero next means retain the applied style.
    StyleId add_named_style(NamedStyle style);
    void update_named_style(const NamedStyle& style);
    void remove_named_style(StyleId id);
    void apply_named_style(ParagraphId paragraph, StyleId id, bool reset_characters = true);

    // goal: Store anchored semantic objects in the same atomic revision as text.
    // pre: Ranges/anchors reference current draft UTF-8 boundaries. Names are
    //      nonempty single-line UTF-8, unique by exact bytes; REF targets exist.
    // result: Fresh document-local IDs, never reused after rollback/undo. Removal
    //         of a bookmark leaves referencing fields explicitly unresolved.
    // internals: Snapshot-owned vectors, transformed by the same elementary maps
    //            as live ranges; undo restores metadata with the immutable state.
    BookmarkId add_bookmark(std::string name, TextRange range);
    void remove_bookmark(BookmarkId id);
    FieldId add_field(FieldKind kind, Anchor at, BookmarkId target = 0);
    void remove_field(FieldId id);
    // goal: Insert authored structure in the same transaction/history as its text.
    // pre: before is a block index (including end) in parent; dimensions positive.
    // result: Fresh table and nonempty cell stories; read their IDs via state().
    // internals: Allocates from the document's shared monotonic ID space; ordered
    //            parent blocks own the table and its row-major cell stories.
    ObjectId insert_table(StoryId parent, std::size_t before, std::size_t rows, std::size_t columns);
    // Insert an empty row/column at index 0..dimension, preserving existing IDs.
    // Result dimensions are at most 64 each. New cells copy adjacent cell paragraph
    // formatting without page-break-before; late-caret undo maps to that neighbor.
    // Invalid index/dimensions throw before mutation; one enclosing edit is atomic.
    void insert_table_row(ObjectId table, std::size_t before);
    void insert_table_column(ObjectId table, std::size_t before);
    // Remove one indexed band and all owned/nested content. Remaining IDs/order
    // survive. Removed ranges collapse to the next band (otherwise previous),
    // retaining their column/row. Removing the last band removes the whole table.
    // Invalid index throws; the enclosing edit supplies exact atomic undo.
    void remove_table_row(ObjectId table, std::size_t index);
    void remove_table_column(ObjectId table, std::size_t index);
    // Empty restores automatic equal columns. Otherwise one preferred twip width
    // per column, each >216 (cell padding); total must fit Twips. Validate before
    // mutation; equal values are a no-op. No text/selection IDs are changed.
    void set_table_column_widths(ObjectId table, const std::vector<Twips>& widths);
    // Merge the closure of a nonempty rectangle into its upper-left owner. Retain
    // ordered paragraph/object IDs, move owned blocks, and publish one history step.
    StoryId merge_table_cells(ObjectId table,TableCellAddress rectangle);
    // Split one owner into rows/columns. Refine the shared grid if necessary;
    // preserve other extents and retain all source content in the upper-left cell.
    void split_table_cell(ObjectId table,StoryId cell,std::size_t rows,std::size_t columns);
    // Split before an interior row without cutting vertical spans. The original
    // ID retains upper rows; a fresh lower table copies widths/properties. Insert
    // one fresh empty parent paragraph between them. All content IDs survive.
    // Returns lower table ID; invalid boundary throws without publication.
    ObjectId split_table(ObjectId table,std::size_t before_row);
    // Join the compatible next sibling returned by table_join_candidate. Retain
    // first table ID and all cell/content IDs, rebase lower spans, consume only
    // the eligible empty separator. Its live carets map to lower cell text; Undo
    // restores exact IDs/topology/carets. Invalid candidate throws atomically.
    void join_tables(ObjectId first);
    // Validate physical alignment/indent and UTF-8 metadata before assignment;
    // equal values are no-ops. Text, cell IDs and live selections remain unchanged.
    void set_table_properties(ObjectId table,const TableProperties& properties);
    // Move an existing body table before a direct body paragraph and set its
    // margin-relative square-wrapping placement. IDs/content/ranges survive;
    // invalid owners reject before mutation. One enclosing edit supplies Undo.
    void move_table(ObjectId table,ParagraphId before,const TablePlacement& placement);
    // goal: Align the complete content flow within one existing cell's inner box.
    // pre: cell is a table-cell story; alignment is top/center/bottom.
    // result: Equal values are a no-op; invalid owner/enum throws before assignment.
    // internals: Store on the stable owning story; merge keeps the upper-left
    //            property, split/bands inherit it, table split/join move it intact.
    void set_cell_vertical_alignment(StoryId cell,CellVerticalAlignment alignment);
    // Existing cell owner, bounded nonnegative physical padding; no-op/history as usual.
    void set_cell_margins(StoryId cell,const CellMargins& margins);
    // goal: Set direct-cell wrapping/fitting/default-padding policy atomically.
    // pre: Existing cell owner; independent nested cells are not changed.
    // result: Equal values are no-ops; opting out of inheritance materializes the
    //         current effective margins. Source text/styles/IDs remain unchanged.
    // internals: Store on Story; ordinary snapshot/history and layout consume it.
    void set_cell_options(StoryId cell,const CellOptions& options);
    // Cell-owned fill/pattern; equal values are no-ops, nested cells independent.
    void set_cell_shading(StoryId cell,const CellShading& shading);
    // Rotate direct cell paragraph flow; nested tables retain independent orientation.
    // Existing cell/valid enum required. Equal values are no-ops; normal atomic history.
    void set_cell_text_direction(StoryId cell,CellTextDirection direction);
    // goal: Repeat a contiguous leading row prefix on continuation pages.
    // pre: Existing table; count <= rows, with no cell crossing its end boundary.
    // result: Equal values are no-ops; invalid prefix rejects atomically.
    // internals: Store only source count; layout instances never duplicate ownership.
    void set_table_header_rows(ObjectId table,std::size_t count);
    // Shared grid segments within a closed cell rectangle. nullopt restores style
    // inheritance; line=none explicitly removes edges. Hidden merged edges retain
    // formatting without painting and become visible again after splitting.
    void format_table_borders(ObjectId table,TableCellAddress box,BorderScope scope,std::optional<CellBorder> border);
    // goal: Set one logical row's auto/minimum/exact height without changing content.
    // pre: Existing table/row; automatic uses zero, others positive twips.
    // result: Invalid values reject, identical values are no-ops; normal atomic Undo.
    // internals: Validate a complete private row vector, retire all-auto storage.
    void set_table_row_height(ObjectId table,std::size_t row,TableRowHeight height);
    // Clear selected owned cell contents, retaining each first paragraph and table
    // membership/style. Nested tables/attachments/fields are removed atomically.
    // Validate all cell IDs/duplicates before mutation; empty input is a no-op.
    void clear_table_cells(ObjectId table, const std::vector<StoryId>& cells);
    // goal: Add an image, text-box flow or note at a collapsed existing bookmark.
    // pre: anchor exists; frame dimensions positive; tail is the last text frame.
    // result: New object; boxes/footnotes/endnotes receive one matching content
    //         story/empty paragraph. Notes are not floating frames; this command
    //         does not yet imply inline marker layout, numbering or DOCX support.
    //         link_text_box extends the same story without cloning its text.
    // internals: Snapshot-owned objects/stories, validated before publication.
    ObjectId add_anchored_object(AnchoredKind kind, BookmarkId anchor, const FrameGeometry& geometry = {});
    // goal: Insert one source-addressable note reference and its owned text story.
    // pre: UTF-8 scalar position in a body/table-cell paragraph; kind is footnote
    //      or endnote. The enclosing Document edit owns rollback/publication.
    // result: Fresh note ID, exclusive collapsed bookmark and one U+FFFC slot.
    //         Erasing the slot deletes the owned note; Undo restores both.
    // internals: Reuse insert/bookmark/add_anchored_object and ownership closure.
    //            This does not enable note layout, numbering or DOCX admission.
    ObjectId insert_note(Position at,AnchoredKind kind);
    // Validate/copy document-wide note policy in one atomic history entry.
    // Equal values are a no-op; invalid enums/start throw without assignment.
    // Layout/number projection consumes the immutable settings, never text edits.
    void set_note_settings(const NoteSettings& settings);
    // Set/reset the owned leading numeral's appearance without modifying note
    // text or reference spans. Managed notes only; validates style, supports Undo.
    void set_note_marker(ObjectId note,const std::optional<NoteMarker>& marker);
    // goal: Reanchor/reposition one floating image or text frame in one atomic edit.
    // pre: Existing image/text-box ID, collapsed bookmark, positive frame size and valid wrap.
    // result: Preserve object/content/pixels/linked-flow IDs; identical placement is a no-op.
    //         Invalid anchor/geometry/ownership cycles throw without changing the draft.
    // internals: Validate a private candidate through existing structural/anchor rules.
    //            A text frame may contain a table; layout/UI support is a separate profile.
    void set_object_placement(ObjectId id, BookmarkId anchor, const FrameGeometry& geometry);
    // goal: Add an anchored image with independently owned decoded RGBA8 pixels.
    // pre: Existing collapsed bookmark, valid frame and ImageData dimensions/bytes.
    // result: Fresh object with immutable copied pixels; invalid input publishes nothing.
    // internals: Validate/copy ImageData, reuse add_anchored_object for topology/history.
    //            This resource command does not yet imply image layout or clipboard input.
    ObjectId add_image(BookmarkId anchor, const FrameGeometry& geometry, std::uint32_t width,
        std::uint32_t height, std::span<const std::uint8_t> rgba);
    ObjectId link_text_box(ObjectId tail, BookmarkId anchor, const FrameGeometry& geometry);
    // goal: Delete a table or anchored object and all owned/nested content atomically.
    // pre: id exists; removing any text frame removes its complete linked flow.
    // result: Owned bookmarks/fields disappear; external REF targets stay missing.
    //         Live ranges collapse to an attachment/parent paragraph; undo is exact.
    // internals: Collect the ownership closure, record paragraph-removal maps and
    //            remove topology/text together. Unused external anchors are retained.
    void remove_table(ObjectId id);
    void remove_anchored_object(ObjectId id);
    // Borrowed read-only draft; references expire on mutation or action return.
    const DocumentState& state() const noexcept { return draft_; }
private:
    friend class Document;
    Edit(DocumentState& draft, ParagraphId& next_id);
    std::size_t index(ParagraphId id) const;
    ParagraphId allocate_id();
    void check_anchor(Anchor at) const;
    void transform_metadata(const detail::Mutation& mutation);
    Story& story(StoryId id);
    std::pair<StoryId, std::size_t> paragraph_block(ParagraphId id) const;
    void remove_structure(ObjectId id, bool table);
    void insert_table_band(ObjectId id, std::size_t before, bool row);
    void remove_table_band(ObjectId id, std::size_t index, bool row);
    void remove_owned_content(const std::vector<ObjectId>& tables, const std::vector<ObjectId>& objects,
        const std::vector<StoryId>& stories, Position fallback);
    DocumentState& draft_;
    ParagraphId& next_id_;
    bool changed_ = false;
    StoryId new_table_cell(ObjectId table,StoryId neighbor);
    void assign_table(Table table);
    std::vector<detail::Mutation> mutations_;
};

struct Change {
    Snapshot before;
    Snapshot after;
    // True for replace_document and for Undo/Redo crossing that history entry.
    // Hosts can invalidate file associations without inspecting labels or IDs.
    // Ordinary edits, including edits adjacent to a replacement, report false.
    bool document_replaced = false;
    ParagraphId inline_text = 0; // Trusted single-paragraph replacement; zero requires general invalidation.
};

namespace detail { struct Observer; }

// goal: Scope a content-change subscription to its recipient's lifetime.
// pre: Create, move and destroy on the Document's owner thread.
// post: Destruction disables callbacks, including a pending notification.
// internals: Owns an observer token; Document retains weak references only.
class Connection {
public:
    Connection() = default;
    Connection(Connection&& other) noexcept;
    Connection& operator=(Connection&& other) noexcept;
    ~Connection();
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
private:
    friend class Document;
    explicit Connection(std::shared_ptr<detail::Observer> observer);
    std::shared_ptr<detail::Observer> observer_;
};

// goal: Own one canonical document, atomic transactions and bounded undo history.
// pre: All methods except snapshot() run on the construction thread; observer
//      callbacks must be noexcept and may read/subscribe but must not mutate.
// post: Successful edits/undo/redo publish a new monotonic revision, then notify.
//       An action that throws publishes nothing and adds no history entry.
// internals: Edit builds a copy-on-write draft; atomic shared_ptr publication
//            permits background snapshot readers. History shares immutable states.
class Document {
public:
    using Callback = void (*)(void*, const Change&) noexcept;
    explicit Document(std::size_t history_limit = 128);
    // Restore a complete validated checkpoint into a new owner/history. Deep-copy
    // input allocations; reject invalid text/styles/topology or an unsafe ID frontier.
    explicit Document(DocumentCheckpoint checkpoint, std::size_t history_limit = 128);
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;
    Snapshot snapshot() const noexcept;
    DocumentCheckpoint checkpoint() const; // Owner-thread coherent state + ID frontier.
    bool edit(std::string label, const std::function<void(Edit&)>& action);
    // Require the snapshot revision used by an AI/background proposal. Mismatch
    // throws RevisionConflict before invoking action; all state remains unchanged.
    bool edit(std::uint64_t expected_revision, std::string label,
              const std::function<void(Edit&)>& action);
    // Allocate a document-local transient undo group. Consecutive publications
    // with this token undo together; other edits/undo/redo close the merge chain.
    std::uint64_t new_edit_group();
    bool edit_grouped(std::uint64_t group, std::string label, const std::function<void(Edit&)>& action);
    bool undo();
    bool redo();
    bool can_undo() const;
    bool can_redo() const;
    std::string undo_label() const;
    std::string redo_label() const;
    void clear_history();
    Connection observe(Callback callback, void* context);
    // goal: Track endpoints at valid current UTF-8 boundaries, without a content edit.
    // pre: Owner thread, outside an edit/notification; paragraph IDs must exist.
    // result: Independent handle; equal-position insertion follows each affinity.
    // internals: Weak registration plus operation maps; history restores exact
    //            pre-deletion endpoints for handles that existed during the edit.
    LiveRange track(TextRange range);
private:
    friend class TextEditor;
    // Controlled text primitive: no topology changes or object atoms. The editor
    // supplies canonical UTF-8 endpoints and one resolved insertion style.
    void replace_inline(std::uint64_t group,ParagraphId,std::size_t first,std::size_t last,
                        std::string_view text,const CharacterStyle&);
    bool edit_impl(std::uint64_t revision, std::uint64_t group, std::string label,
                   const std::function<void(Edit&)>& action,ParagraphId inline_text=0);
    struct History {
        Snapshot state;
        std::string label;
        std::vector<detail::Mutation> mutations;
        std::vector<detail::RangeRestore> ranges;
    };
    std::vector<detail::RangeRestore> prepare_ranges(
        const std::vector<detail::Mutation>& mutations,
        const std::vector<detail::RangeRestore>& saved, bool forward);
    void publish_ranges(const std::vector<detail::RangeRestore>& ranges) noexcept;
    void check_owner() const;
    void check_write() const;
    void notify(const Change& change, const std::vector<std::weak_ptr<detail::Observer>>& listeners) noexcept;
    void trim_history();
    const std::thread::id owner_;
    const std::size_t history_limit_;
    std::atomic<Snapshot> current_;
    ParagraphId next_id_ = 2;
    std::uint64_t next_group_ = 1;
    std::uint64_t merge_group_ = 0;
    std::vector<History> undo_;
    std::vector<History> redo_;
    std::vector<std::weak_ptr<detail::Observer>> observers_;
    std::vector<std::weak_ptr<detail::RangeState>> ranges_;
    bool editing_ = false;
    bool notifying_ = false;
};

} // namespace turjan
