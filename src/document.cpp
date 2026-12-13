// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include "document_index.h"
#include "character_format_internal.h"
#include "named_styles_internal.h"
#include "hyperlink_internal.h"
#include <utf8proc.h>
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
#include <unordered_set>

namespace turjan {
namespace detail {
struct RangeState {
    TextRange value;
    const std::thread::id owner = std::this_thread::get_id();
};
struct Observer {
    Document::Callback callback;
    void* context;
    bool active = true;
};
}
namespace {
Anchor transform(Anchor anchor, detail::Mutation mutation, bool forward) noexcept;

// Delegate Unicode decoding to utf8proc. Preserve authored bytes: do not normalize.
void validate_text(std::string_view text) {
    if (text.size() > static_cast<std::size_t>(std::numeric_limits<utf8proc_ssize_t>::max()))
        throw std::length_error("Text exceeds the Unicode decoder's length range");
    std::size_t offset = 0;
    while (offset < text.size()) {
        utf8proc_int32_t codepoint = 0;
        const auto count = utf8proc_iterate(
            reinterpret_cast<const utf8proc_uint8_t*>(text.data() + offset),
            static_cast<utf8proc_ssize_t>(text.size() - offset), &codepoint);
        if (count < 1) throw std::invalid_argument("Text must be valid UTF-8");
        if (codepoint == 0 || codepoint == '\r')
            throw std::invalid_argument("NUL and CR are not paragraph text; use LF for a soft break");
        offset += static_cast<std::size_t>(count);
    }
}

// A valid paragraph is already decoded. A byte position may not split a codepoint.
void check_boundary(std::string_view text, std::size_t offset) {
    if (offset > text.size()) throw std::out_of_range("Text position exceeds the paragraph");
    if (offset < text.size() && (static_cast<unsigned char>(text[offset]) & 0xC0) == 0x80)
        throw std::invalid_argument("Text position splits a UTF-8 codepoint");
}

std::uint64_t next_revision(std::uint64_t revision) {
    if (revision == std::numeric_limits<std::uint64_t>::max())
        throw std::overflow_error("Document revision space exhausted");
    return revision + 1;
}

struct EditingScope {
    bool& active;
    explicit EditingScope(bool& flag) : active(flag) { active = true; }
    ~EditingScope() { active = false; }
};
}

// The stateful Unicode algorithm must see every adjacent pair, including pairs
// that do not create a break (regional indicators and emoji ZWJ sequences).
std::vector<std::size_t> grapheme_boundaries(std::string_view text) {
    validate_text(text);
    std::vector<std::size_t> result{0};
    utf8proc_int32_t previous = 0;
    utf8proc_int32_t state = 0;
    std::size_t offset = 0;
    while (offset < text.size()) {
        utf8proc_int32_t current = 0;
        const auto count = utf8proc_iterate(
            reinterpret_cast<const utf8proc_uint8_t*>(text.data() + offset),
            static_cast<utf8proc_ssize_t>(text.size() - offset), &current);
        if (offset && utf8proc_grapheme_break_stateful(previous, current, &state))
            result.push_back(offset);
        previous = current;
        offset += static_cast<std::size_t>(count);
    }
    if (!text.empty()) result.push_back(text.size());
    return result;
}

const char* unicode_version() noexcept { return utf8proc_unicode_version(); }

LiveRange::LiveRange(std::shared_ptr<detail::RangeState> state) : state_(std::move(state)) {}
TextRange LiveRange::value() const {
    if (std::this_thread::get_id() != state_->owner)
        throw std::logic_error("Live ranges require the owner thread");
    return state_->value;
}
// Structural editor commands supply validated endpoints after publication. Keeping
// this registration lets undo restore the command's original caret exactly.
void LiveRange::reposition(TextRange range) { (void)value(); state_->value = range; }

Edit::Edit(DocumentState& draft, ParagraphId& next_id) : draft_(draft), next_id_(next_id) {}

// Paragraph storage remains a copy-on-write registry; story blocks own ordering.
std::size_t Edit::index(ParagraphId id) const {
    if(const auto* index=detail::document_index(draft_)) return index->paragraphs.at(id);
    for (std::size_t i = 0; i < draft_.paragraphs.size(); ++i)
        if (draft_.paragraphs[i]->id == id) return i;
    throw std::out_of_range("Unknown paragraph id");
}

ParagraphId Edit::allocate_id() {
    if (next_id_ == std::numeric_limits<ParagraphId>::max())
        throw std::overflow_error("Document object id space exhausted");
    return next_id_++;
}

// Copy only the affected paragraph; snapshots retain the original allocation.
void Edit::insert(Position at, std::string_view text) {
    validate_text(text);
    const auto i = index(at.paragraph);
    check_boundary(draft_.paragraphs[i]->text, at.byte_offset);
    if (text.empty()) return;
    auto paragraph = std::make_shared<Paragraph>(*draft_.paragraphs[i]);
    paragraph->characters = detail::insert_characters(*paragraph, at.byte_offset, text.size());
    paragraph->hyperlinks = detail::insert_hyperlinks(*paragraph, at.byte_offset, text.size());
    paragraph->text.insert(at.byte_offset, text);
    mutations_.push_back({detail::Mutation::insert, at.paragraph, 0, at.byte_offset, text.size()});
    draft_.paragraphs[i] = std::move(paragraph);
    transform_metadata(mutations_.back());
    changed_ = true;
}

// Both endpoints are byte boundaries; grapheme-aware navigation is a later layer.
void Edit::erase(ParagraphId paragraph, std::size_t first, std::size_t last) {
    const auto& text = draft_.paragraphs[index(paragraph)]->text;
    check_boundary(text, first);
    check_boundary(text, last);
    if (first > last) throw std::invalid_argument("Text range is reversed");
    if (first == last) return;
    // Remove note ownership before projecting the source erase. This internal
    // closure deliberately leaves the selected slots for this one erase operation.
    std::unordered_set<ObjectId> selected_anchors;
    for(const auto& bookmark:std::as_const(draft_).bookmarks) {
        const auto at=bookmark.range.first.position;
        if(at.paragraph==paragraph && at.byte_offset>=first && at.byte_offset<last) selected_anchors.insert(bookmark.id);
    }
    std::erase_if(draft_.fields.write(),[&](const auto& field) {return field.inline_value && field.at.position.paragraph==paragraph && field.at.position.byte_offset>=first && field.at.position.byte_offset<last;});
    std::vector<ObjectId> notes;
    for(const auto& object:std::as_const(draft_).objects)
        if(object.inline_reference && selected_anchors.contains(object.anchor)) notes.push_back(object.id);
    if(!notes.empty()) remove_owned_content({},notes,{}, {paragraph,first});
    const auto i=index(paragraph);
    auto replacement = std::make_shared<Paragraph>(*draft_.paragraphs[i]);
    replacement->characters = detail::erase_characters(*replacement, first, last);
    replacement->hyperlinks = detail::erase_hyperlinks(*replacement, first, last);
    replacement->text.erase(first, last - first);
    mutations_.push_back({detail::Mutation::erase, paragraph, 0, first, last - first});
    draft_.paragraphs[i] = std::move(replacement);
    transform_metadata(mutations_.back());
    changed_ = true;
}

// Simple case keeps one scalar per scalar. Record only byte-length changes,
// preserving metadata/ranges without a dense map for ordinary ASCII casing.
void Edit::change_case(ParagraphId id,std::size_t first,std::size_t last,CaseChange change) {
    if (change != CaseChange::upper && change != CaseChange::lower && change != CaseChange::toggle)
        throw std::invalid_argument("Unknown case conversion");
    const auto i = index(id);
    const auto& source = draft_.paragraphs[i]->text;
    check_boundary(source,first); check_boundary(source,last);
    if (first > last) throw std::invalid_argument("Text range is reversed");
    if (first == last) return;
    std::string converted; converted.reserve(source.size());
    std::vector<std::pair<std::size_t,std::size_t>> boundaries{{0,0}};
    for (std::size_t at = 0; at < source.size();) {
        utf8proc_int32_t scalar = 0;
        const auto count = utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(source.data()+at),
            static_cast<utf8proc_ssize_t>(source.size()-at),&scalar);
        if (count <= 0) throw std::invalid_argument("Invalid case-conversion UTF-8");
        auto mapped = scalar;
        if (at >= first && at < last) {
            const auto upper = utf8proc_toupper(scalar), lower = utf8proc_tolower(scalar);
            mapped = change == CaseChange::upper ? upper : change == CaseChange::lower ? lower : scalar == lower ? upper : lower;
        }
        utf8proc_uint8_t encoded[4]; const auto size = utf8proc_encode_char(mapped,encoded);
        converted.append(reinterpret_cast<const char*>(encoded),static_cast<std::size_t>(size));
        at += static_cast<std::size_t>(count);
        if (size != count) boundaries.push_back({at,converted.size()});
    }
    if (converted == source) return;
    auto replacement = std::make_shared<Paragraph>(*draft_.paragraphs[i]);
    replacement->text = std::move(converted);
    auto position = [&](std::size_t at) {
        const auto next = std::upper_bound(boundaries.begin(),boundaries.end(),at,
            [](std::size_t value,const auto& pair) { return value < pair.first; });
        const auto& prior = *std::prev(next);
        return prior.second+(at-prior.first);
    };
    for (auto& span : replacement->characters) { span.first = position(span.first); span.last = position(span.last); }
    for (auto& link : replacement->hyperlinks) { link.first = position(link.first); link.last = position(link.last); }
    auto mapping = std::make_shared<const std::vector<std::pair<std::size_t,std::size_t>>>(std::move(boundaries));
    mutations_.push_back({detail::Mutation::text_transform,id,0,0,source.size(),std::move(mapping)});
    draft_.paragraphs[i] = std::move(replacement);
    transform_metadata(mutations_.back());
    changed_ = true;
}

// IDs are never reused, including after undo or an aborted transaction.
ParagraphId Edit::append_paragraph(std::string_view text) {
    return append_paragraph(body_story, text);
}

// The compatibility overload targets the body. New child stories receive their
// initial paragraph here as well; undo maps late child ranges to the body start.
ParagraphId Edit::append_paragraph(StoryId owner, std::string_view text) {
    return insert_paragraph(owner,story(owner).blocks.size(),text);
}
// Newly inserted paragraph IDs do not reorder any existing identity. Late undo
// ranges fall back to the nearest direct story paragraph at this insertion point.
ParagraphId Edit::insert_paragraph(StoryId owner,std::size_t before,std::string_view text) {
    validate_text(text);
    auto& blocks = story(owner).blocks;
    if(before>blocks.size()) throw std::out_of_range("Paragraph insertion exceeds story");
    Position preceding{1, 0};
    for(const auto& block:story(body_story).blocks) if(block.kind==BlockKind::paragraph) { preceding={block.id,0}; break; }
    bool found=false;
    for(std::size_t i=0;i<before;++i) if(blocks[i].kind==BlockKind::paragraph) {
        preceding={blocks[i].id,find_paragraph(draft_,blocks[i].id).text.size()}; found=true;
    }
    if(!found) for(auto i=before;i<blocks.size();++i) if(blocks[i].kind==BlockKind::paragraph) { preceding={blocks[i].id,0}; break; }
    const auto id = allocate_id();
    auto paragraph = std::make_shared<const Paragraph>(Paragraph{id, std::string(text)});
    draft_.paragraphs.reserve(draft_.paragraphs.size() + 1);
    blocks.reserve(blocks.size() + 1);
    mutations_.push_back({detail::Mutation::append, id, preceding.paragraph, preceding.byte_offset, 0});
    draft_.paragraphs.push_back(std::move(paragraph));
    blocks.insert(blocks.begin()+static_cast<std::ptrdiff_t>(before),{BlockKind::paragraph,id});
    transform_metadata(mutations_.back());
    changed_ = true;
    return id;
}

// Splitting preserves the first identity; the trailing paragraph gets a fresh id.
ParagraphId Edit::split_paragraph(Position at) {
    const auto i = index(at.paragraph);
    const auto [owner, block] = paragraph_block(at.paragraph);
    auto& blocks = story(owner).blocks;
    const auto& original = *draft_.paragraphs[i];
    check_boundary(original.text, at.byte_offset);
    const auto id = allocate_id();
    auto first = std::make_shared<const Paragraph>(Paragraph{original.id, original.text.substr(0, at.byte_offset), original.style,
        detail::slice_characters(original, 0, at.byte_offset, original.style.character), original.style_definition, original.page_break_override, detail::slice_hyperlinks(original,0,at.byte_offset), original.list});
    auto second = std::make_shared<const Paragraph>(Paragraph{id, original.text.substr(at.byte_offset), original.style,
        detail::slice_characters(original, at.byte_offset, original.text.size(), original.style.character), original.style_definition, original.page_break_override, detail::slice_hyperlinks(original,at.byte_offset,original.text.size()), original.list, original.section_end});
    draft_.paragraphs.reserve(draft_.paragraphs.size() + 1);
    blocks.reserve(blocks.size() + 1);
    mutations_.push_back({detail::Mutation::split, at.paragraph, id, at.byte_offset, 0});
    draft_.paragraphs.insert(draft_.paragraphs.begin() + static_cast<std::ptrdiff_t>(i + 1), std::move(second));
    draft_.paragraphs[i] = std::move(first);
    blocks.insert(blocks.begin() + static_cast<std::ptrdiff_t>(block + 1), {BlockKind::paragraph, id});
    transform_metadata(mutations_.back());
    changed_ = true;
    return id;
}

// Only consecutive paragraph blocks in the same story can join. A table or
// unrelated registry entry can never be crossed by this compatibility operation.
void Edit::join_paragraphs(ParagraphId first, ParagraphId second) {
    const auto i = index(first);
    const auto j = index(second);
    const auto [owner, block] = paragraph_block(first);
    auto& blocks = story(owner).blocks;
    if (block + 1 >= blocks.size() || blocks[block + 1] != Block{BlockKind::paragraph, second})
        throw std::invalid_argument("Join requires adjacent paragraph blocks in one story");
    auto joined = std::make_shared<Paragraph>(*draft_.paragraphs[i]);
    joined->characters = detail::join_characters(*joined, *draft_.paragraphs[j]);
    joined->hyperlinks = detail::join_hyperlinks(*joined, *draft_.paragraphs[j]);
    joined->text += draft_.paragraphs[j]->text;
    joined->section_end = draft_.paragraphs[j]->section_end;
    mutations_.push_back({detail::Mutation::join, first, second, draft_.paragraphs[i]->text.size(), 0});
    draft_.paragraphs[i] = std::move(joined);
    draft_.paragraphs.erase(draft_.paragraphs.begin() + static_cast<std::ptrdiff_t>(j));
    blocks.erase(blocks.begin() + static_cast<std::ptrdiff_t>(block + 1));
    transform_metadata(mutations_.back());
    changed_ = true;
}

// Persistent anchors use the identical mapping rules as transient view ranges.
// Values live in the draft, so publication/rollback/undo are already atomic.
void Edit::transform_metadata(const detail::Mutation& mutation) {
    const auto& source=std::as_const(draft_);
    for (std::size_t n=0;n<source.bookmarks.size();++n) {
        const auto& old=source.bookmarks[n];
        if(old.range.first.position.paragraph!=mutation.paragraph && old.range.last.position.paragraph!=mutation.paragraph &&
           old.range.first.position.paragraph!=mutation.second && old.range.last.position.paragraph!=mutation.second) continue;
        auto& bookmark=draft_.bookmarks[n];
        bookmark.range.first = transform(bookmark.range.first, mutation, true);
        bookmark.range.last = transform(bookmark.range.last, mutation, true);
    }
    for (std::size_t n=0;n<source.fields.size();++n) if(source.fields[n].at.position.paragraph==mutation.paragraph || source.fields[n].at.position.paragraph==mutation.second) {
        auto& field=draft_.fields[n];field.at=transform(field.at,mutation,true);
    }
}

void Edit::check_anchor(Anchor at) const {
    const auto i = index(at.position.paragraph);
    check_boundary(draft_.paragraphs[i]->text, at.position.byte_offset);
    if (at.affinity != Affinity::before && at.affinity != Affinity::after)
        throw std::invalid_argument("Unknown anchor affinity");
}

// Names are internal Unicode labels; any Word/DOCX name restriction belongs to
// the format adapter with explicit mapping/loss reporting, not silent truncation.
BookmarkId Edit::add_bookmark(std::string name, TextRange range) {
    validate_text(name);
    if (name.empty() || name.find_first_of("\n\t") != std::string::npos)
        throw std::invalid_argument("Bookmark name must be a nonempty single-line label");
    check_anchor(range.first);
    check_anchor(range.last);
    if (paragraph_story(draft_, range.first.position.paragraph) != paragraph_story(draft_, range.last.position.paragraph))
        throw std::invalid_argument("Bookmark endpoints must belong to the same story");
    for (const auto& bookmark : draft_.bookmarks)
        if (bookmark.name == name) throw std::invalid_argument("Duplicate bookmark name");
    const auto id = allocate_id();
    draft_.bookmarks.push_back({id, std::move(name), range});
    changed_ = true;
    return id;
}

// Dangling field references are retained by stable ID and reported at evaluation.
void Edit::remove_bookmark(BookmarkId id) {
    for (const auto& object : draft_.objects)
        if (object.anchor == id) throw std::invalid_argument("Remove attached objects before their anchor bookmark");
    const auto i = std::find_if(draft_.bookmarks.begin(), draft_.bookmarks.end(),
                              [&](const auto& b) { return b.id == id; });
    if (i == draft_.bookmarks.end()) throw std::out_of_range("Unknown bookmark id");
    std::erase_if(draft_.indexes,[&](const auto& index) {return index.extent==id;});
    draft_.bookmarks.erase(i);
    changed_ = true;
}

// An actual inline object will consume layout space later; no sentinel bytes or
// generated page-number strings are inserted into authored paragraph text now.
// Inline fields share source atom ownership with images/notes; cached results
// and Word instructions remain immutable values inside the document snapshot.
FieldId Edit::insert_field(Position at,FieldKind kind,std::string instruction,std::string cached) {
    if(kind!=FieldKind::page && kind!=FieldKind::num_pages && kind!=FieldKind::cached) throw std::invalid_argument("Unsupported inline field kind");
    validate_text(instruction);validate_text(cached);if(instruction.empty()) throw std::invalid_argument("Empty field instruction");
    insert(at,note_reference_character);const auto id=allocate_id();draft_.fields.push_back({id,kind,{at},0,true,std::move(instruction),std::move(cached)});changed_=true;return id;
}
// Local control changes keep the same atomic source and metadata. The host chooses
// displayed date text explicitly; this operation never uses the clock or locale.
void Edit::set_control_value(FieldId id,std::string text,std::optional<std::string> iso_date) {
    validate_text(text);auto field=std::find_if(draft_.fields.begin(),draft_.fields.end(),[&](const auto& f) {return f.id==id;});
    if(field==draft_.fields.end() || !field->inline_value || field->kind!=FieldKind::cached || (!field->control && !field->date) || !field->property.empty())
        throw std::invalid_argument("Not a local content control");
    if(field->control && field->control->kind==ControlKind::dropdown && text!=field->cached &&
       std::none_of(field->control->items.begin(),field->control->items.end(),[&](const auto& item) {return item.display==text;}))
        throw std::invalid_argument("Choose a value from the list");
    if(field->date) {
        if(!iso_date) throw std::invalid_argument("Enter the date as YYYY-MM-DD");validate_text(*iso_date);
        if(*iso_date!=field->date->iso) {
            if(iso_date->size()>64 || iso_date->find_first_not_of("0123456789-T:+.Z")!=std::string::npos) throw std::invalid_argument("Enter the date as YYYY-MM-DD");
            if(iso_date->size()<10 || (*iso_date)[4]!='-' || (*iso_date)[7]!='-') throw std::invalid_argument("Enter the date as YYYY-MM-DD");
            int year=0,month=0,day=0;
            for(std::size_t n=0;n<10;++n) if(n!=4 && n!=7) {
                const auto c=(*iso_date)[n];if(c<'0' || c>'9') throw std::invalid_argument("Enter the date as YYYY-MM-DD");
                auto& value=n<4 ? year : n<7 ? month : day;value=value*10+c-'0';
            }
            const int days[]{31,28,31,30,31,30,31,31,30,31,30,31};
            const bool leap=year%4==0 && (year%100!=0 || year%400==0);
            if(year<1 || month<1 || month>12 || day<1 || day>days[month-1]+(month==2 && leap)) throw std::invalid_argument("Enter a valid calendar date");
        }
    } else if(iso_date) throw std::invalid_argument("Only a date control accepts an ISO date");
    if(text==field->cached && (!iso_date || *iso_date==field->date->iso)) return;
    field->cached=std::move(text);if(iso_date) field->date->iso=std::move(*iso_date);changed_=true;
}
// Metadata edits participate in ordinary atomic history; fields retain stable IDs.
void Edit::set_property(std::string name,std::string value) {
    validate_text(name);validate_text(value);if(name.empty()) throw std::invalid_argument("Empty property name");
    const auto at=draft_.properties.find(name);if(at!=draft_.properties.end() && at->second==value) return;
    draft_.properties[std::move(name)]=std::move(value);changed_=true;
}
FieldId Edit::add_field(FieldKind kind, Anchor at, BookmarkId target) {
    check_anchor(at);
    bool references = false;
    switch (kind) {
    case FieldKind::bookmark_text: case FieldKind::bookmark_page: references = true; break;
    case FieldKind::page: case FieldKind::num_pages: break;
    default: throw std::invalid_argument("Unknown field kind");
    }
    if (references) {
        const auto i = std::find_if(draft_.bookmarks.begin(), draft_.bookmarks.end(),
                                  [&](const auto& b) { return b.id == target; });
        if (i == draft_.bookmarks.end()) throw std::out_of_range("Unknown field target bookmark");
    } else if (target != 0) throw std::invalid_argument("Page fields do not take a bookmark target");
    const auto id = allocate_id();
    draft_.fields.push_back({id, kind, at, target});
    changed_ = true;
    return id;
}

// Explicit removal preserves referenced bookmarks; undo restores the same field ID.
void Edit::remove_field(FieldId id) {
    const auto i = std::find_if(draft_.fields.begin(), draft_.fields.end(),
                              [&](const auto& f) { return f.id == id; });
    if (i == draft_.fields.end()) throw std::out_of_range("Unknown field id");
    const auto at=i->at.position;const bool inline_value=i->inline_value;
    draft_.fields.erase(i);
    if(inline_value) erase(at.paragraph,at.byte_offset,at.byte_offset+note_reference_character.size());
    changed_ = true;
}

// Styles belong to immutable paragraph state and undo together with text edits.
void Edit::set_style(ParagraphId id, const ParagraphStyle& style) {
    validate_style(style);
    const auto i = index(id);
    if (draft_.paragraphs[i]->style == style) return;
    auto paragraph = std::make_shared<Paragraph>(*draft_.paragraphs[i]);
    if (paragraph->style_definition && paragraph->style.layout.page_break_before != style.layout.page_break_before)
        paragraph->page_break_override = style.layout.page_break_before;
    paragraph->style = style;
    paragraph->characters = detail::compact_characters(paragraph->characters, style.character);
    draft_.paragraphs[i] = std::move(paragraph);
    changed_ = true;
}

// Page inputs are authored physical units, not dimensions of an FLTK widget.
void Edit::set_page(const PageSetup& page) {
    validate_page(page);
    if (draft_.page == page) return;
    draft_.page = page;
    changed_ = true;
}

Connection::Connection(std::shared_ptr<detail::Observer> observer) : observer_(std::move(observer)) {}
Connection::Connection(Connection&& other) noexcept : observer_(std::move(other.observer_)) {}
Connection::~Connection() { if (observer_) observer_->active = false; }

// Disable the previous recipient before taking over another subscription.
Connection& Connection::operator=(Connection&& other) noexcept {
    if (this != &other) {
        if (observer_) observer_->active = false;
        observer_ = std::move(other.observer_);
    }
    return *this;
}

// A document always contains at least one paragraph, even when its text is empty.
Document::Document(std::size_t history_limit)
    : owner_(std::this_thread::get_id()), history_limit_(history_limit) {
    if (history_limit == 0) throw std::invalid_argument("History limit must be positive");
    auto initial = std::make_shared<DocumentState>();
    initial->revision = 0;
    initial->paragraphs.push_back(std::make_shared<const Paragraph>(Paragraph{1, {}}));
    initial->stories.push_back({body_story, StoryKind::body, 0, {{BlockKind::paragraph, 1}}});
    detail::index_document(initial);
    current_.store(std::move(initial));
}

namespace {
struct ValidatedCheckpoint {
    std::shared_ptr<DocumentState> state;
    ObjectId lowest_identity; // Lowest allocated ID; the fixed body story is not allocated.
};

// Deep-copy and validate a complete state. The ID frontier must exceed every
// identity so a restored or imported graph can never reuse an allocated ID.
ValidatedCheckpoint validate_checkpoint(const DocumentCheckpoint& checkpoint) {
    if (!checkpoint.state) throw std::invalid_argument("Missing checkpoint state");
    auto state = std::make_shared<DocumentState>(*checkpoint.state);
    // Admission also isolates references borrowed from a mutable foreign state.
    // Copy-on-write revision sharing starts only after this ownership boundary.
    if(!state->bookmarks.empty()) state->bookmarks.write();
    if(!state->fields.empty()) state->fields.write();
    if(!state->stories.empty()) state->stories.write();
    if(!state->tables.empty()) state->tables.write();
    if(!state->objects.empty()) state->objects.write();
    if(!state->styles.empty()) state->styles.write();
    if(!state->lists.empty()) state->lists.write();
    validate_page(state->page);
    ObjectId maximum = 1;
    ObjectId minimum = std::numeric_limits<ObjectId>::max();
    const auto note = [&](ObjectId id) {
        maximum = std::max(maximum, id);
        minimum = std::min(minimum, id);
    };
    for (auto& p : state->paragraphs) {
        if (!p) throw std::invalid_argument("Null recovered paragraph");
        validate_text(p->text); validate_style(p->style);
        validate_character_spans(*p);
        validate_hyperlink_spans(*p);
        validate_text(p->style.name); validate_text(p->style.character.family);
        note(p->id);
        p = std::make_shared<const Paragraph>(*p);
    }
    for (const auto& style : state->styles) note(style.id);
    for (const auto& list : state->lists) note(list.id);
    detail::validate_named_styles(*state);
    for (const auto& story : state->stories) if (story.id != body_story) note(story.id);
    for (const auto& table : state->tables) note(table.id);
    std::unordered_map<const ImageData*,std::shared_ptr<const ImageData>> image_resources;
    for (auto& object : state->objects) {
        note(object.id);
        if (object.image) {
            auto& owned=image_resources[object.image.get()];
            if(!owned) owned=std::make_shared<const ImageData>(*object.image);
            object.image=owned;
        }
    }
    std::unordered_set<std::string> names;
    for (const auto& bookmark : state->bookmarks) {
        validate_text(bookmark.name);
        if (bookmark.name.empty() || bookmark.name.find_first_of("\n\t") != std::string::npos || !names.insert(bookmark.name).second)
            throw std::invalid_argument("Invalid recovered bookmark name");
        note(bookmark.id);
    }
    for(const auto& item:state->indexes) note(item.id);
    for (const auto& field : state->fields) {
        note(field.id);
        if (field.kind != FieldKind::bookmark_text && field.kind != FieldKind::bookmark_page &&
            field.kind != FieldKind::page && field.kind != FieldKind::num_pages && field.kind != FieldKind::cached)
            throw std::invalid_argument("Invalid recovered field kind");
        const bool references = field.kind == FieldKind::bookmark_text || field.kind == FieldKind::bookmark_page;
        if ((references && field.target == 0) || (!references && field.target != 0))
            throw std::invalid_argument("Invalid recovered field target");
    }
    validate_structure(*state);
    if (checkpoint.next_id <= maximum) throw std::invalid_argument("Checkpoint ID frontier would reuse identities");
    detail::index_document(state);
    return {std::move(state), minimum};
}
}

// Recovery creates a new document, never patches a live model piecemeal.
Document::Document(DocumentCheckpoint checkpoint, std::size_t history_limit) : Document(history_limit) {
    auto validated = validate_checkpoint(checkpoint);
    next_id_ = checkpoint.next_id;
    current_.store(std::move(validated.state));
}

// Replace the complete graph as one atomic edit. Every old paragraph is reported
// removed so tracked selections collapse to the new start; undo restores them exactly.
void Edit::replace_document(const DocumentCheckpoint& imported) {
    auto replacement = validate_checkpoint(imported);
    if (replacement.lowest_identity < next_id_)
        throw std::invalid_argument("Imported identities must start at the document ID frontier");
    const auto& incoming = *replacement.state;
    const auto& body = find_story(incoming, body_story);
    ParagraphId fallback = incoming.paragraphs.empty() ? 0 : incoming.paragraphs.front()->id;
    for (const auto& block : body.blocks)
        if (block.kind == BlockKind::paragraph) { fallback = block.id; break; }
    if (!fallback) throw std::invalid_argument("Imported document has no paragraph");
    for (const auto& paragraph : draft_.paragraphs)
        mutations_.push_back({detail::Mutation::remove, paragraph->id, fallback, 0, 0});
    draft_ = *replacement.state;
    next_id_ = imported.next_id;
    // The marker follows grouped history naturally; it does not transform ranges.
    mutations_.push_back({detail::Mutation::document_replacement, 0, 0, 0, 0});
    changed_ = true;
}

DocumentCheckpoint Document::checkpoint() const { check_owner(); return {snapshot(), next_id_}; }

// Tokens are never shared across documents or reused after an undo.
std::uint64_t Document::new_edit_group() {
    check_write();
    if (next_group_ == std::numeric_limits<std::uint64_t>::max()) throw std::overflow_error("Undo group space exhausted");
    return next_group_++;
}
bool Document::edit_grouped(std::uint64_t group, std::string label, const std::function<void(Edit&)>& action) {
    if (!group || group >= next_group_) throw std::invalid_argument("Unknown undo group");
    return edit_impl(snapshot()->revision, group, std::move(label), action);
}

Snapshot Document::snapshot() const noexcept { return current_.load(); }

void Document::check_owner() const {
    if (std::this_thread::get_id() != owner_)
        throw std::logic_error("Document commands require the owner thread");
}

void Document::check_write() const {
    check_owner();
    if (editing_ || notifying_)
        throw std::logic_error("Reentrant document commands are not allowed");
}

void Document::trim_history() {
    if (undo_.size() > history_limit_) undo_.erase(undo_.begin());
}

// Snapshot listeners before publication; callbacks observe only committed state.
// Listeners removed by an earlier callback are skipped, even in this notification.
void Document::notify(const Change& change, const std::vector<std::weak_ptr<detail::Observer>>& listeners) noexcept {
    notifying_ = true;
    for (const auto& weak : listeners)
        if (const auto observer = weak.lock(); observer && observer->active)
            observer->callback(observer->context, change);
    notifying_ = false;
}

// Exceptions discard the private draft. Reserve history/listener data before
// publication so allocation failures cannot leave a half-committed edit.
bool Document::edit(std::uint64_t expected_revision, std::string label,
                    const std::function<void(Edit&)>& action) {
    return edit_impl(expected_revision, 0, std::move(label), action);
}

// Grouping affects history only: every keystroke still publishes an observable revision.
bool Document::edit_impl(std::uint64_t expected_revision, std::uint64_t group, std::string label,
                         const std::function<void(Edit&)>& action,ParagraphId inline_text) {
    check_write();
    EditingScope editing(editing_);
    const auto before = snapshot();
    if (before->revision != expected_revision) throw RevisionConflict();
    auto draft = std::make_shared<DocumentState>(*before);
    // The private inline command cannot change identities, order or ownership.
    // Its draft may use the proven index during mutation as well as publication.
    if(inline_text) detail::index_text_document(draft,*before);
    Edit edit(*draft, next_id_);
    action(edit);
    if (!edit.changed_) return false;
    if(inline_text) {
        const auto& paragraph=find_paragraph(*draft,inline_text);
        validate_text(paragraph.text);validate_style(paragraph.style);
        validate_character_spans(paragraph);validate_hyperlink_spans(paragraph);
    } else {
        validate_structure(*draft);
        detail::validate_named_styles(*draft);
    }
    draft->revision = next_revision(before->revision);
    if(inline_text) detail::index_text_document(draft,*before);
    else detail::index_document(draft);
    const auto listeners = observers_;
    auto ranges = prepare_ranges(edit.mutations_, {}, true);
    if (group && merge_group_ == group && !undo_.empty()) {
        auto combined = undo_.back();
        combined.mutations.insert(combined.mutations.end(), edit.mutations_.begin(), edit.mutations_.end());
        undo_.back() = std::move(combined);
    } else {
        undo_.push_back({before, std::move(label), edit.mutations_, ranges});
        trim_history();
    }
    merge_group_ = group;
    redo_.clear();
    Snapshot after = std::move(draft);
    current_.store(after);
    publish_ranges(ranges);
    const bool replaced = std::any_of(edit.mutations_.begin(), edit.mutations_.end(),
        [](const auto& mutation) { return mutation.kind == detail::Mutation::document_replacement; });
    notify({before, after, replaced,inline_text}, listeners);
    return true;
}

// No callback can widen the trusted write set. Existing erase/insert/format
// primitives validate UTF-8/style and transform metadata; graph topology stays.
void Document::replace_inline(std::uint64_t group,ParagraphId paragraph,std::size_t first,std::size_t last,
                              std::string_view text,const CharacterStyle& style) {
    const auto before=snapshot();const auto& source=find_paragraph(*before,paragraph);
    if(source.text.find(note_reference_character)!=std::string::npos || text.find(note_reference_character)!=std::string_view::npos || text.find_first_of("\r\n\f")!=std::string_view::npos)
        throw std::invalid_argument("Inline replacement cannot change structural source");
    if(group && group>=next_group_) throw std::invalid_argument("Unknown undo group");
    // Indexed extents impose cross-range order/overlap constraints. Their anchor
    // transforms must pass the complete validator and general layout route.
    const auto inline_id=before->indexes.empty() ? paragraph : 0;
    edit_impl(before->revision,group,group ? "Typing" : "Replace text",[&](Edit& edit) {
        edit.erase(paragraph,first,last);edit.insert({paragraph,first},text);
        edit.format_characters(paragraph,first,first+text.size(),character_patch(style));
    },inline_id);
}

// Synchronous owner-thread commands target the current revision automatically.
bool Document::edit(std::string label, const std::function<void(Edit&)>& action) {
    return edit(snapshot()->revision, std::move(label), action);
}

// Undo publishes a new revision while reusing the earlier immutable paragraphs.
bool Document::undo() {
    check_write();
    merge_group_ = 0;
    if (undo_.empty()) return false;
    const auto before = snapshot();
    auto restored = std::make_shared<DocumentState>(*undo_.back().state);
    restored->revision = next_revision(before->revision);
    detail::index_document(restored);
    const auto listeners = observers_;
    auto ranges = prepare_ranges(undo_.back().mutations, undo_.back().ranges, false);
    auto history = undo_.back();
    const bool replaced = std::any_of(history.mutations.begin(), history.mutations.end(),
        [](const auto& mutation) { return mutation.kind == detail::Mutation::document_replacement; });
    history.state = before;
    history.ranges = ranges;
    for (auto& range : history.ranges) std::swap(range.before, range.after);
    redo_.push_back(std::move(history));
    undo_.pop_back();
    Snapshot after = std::move(restored);
    current_.store(after);
    publish_ranges(ranges);
    notify({before, after, replaced}, listeners);
    return true;
}

// Redo follows the same publication path; a new edit has already cleared redo.
bool Document::redo() {
    check_write();
    merge_group_ = 0;
    if (redo_.empty()) return false;
    const auto before = snapshot();
    auto restored = std::make_shared<DocumentState>(*redo_.back().state);
    restored->revision = next_revision(before->revision);
    detail::index_document(restored);
    const auto listeners = observers_;
    auto ranges = prepare_ranges(redo_.back().mutations, redo_.back().ranges, true);
    auto history = redo_.back();
    const bool replaced = std::any_of(history.mutations.begin(), history.mutations.end(),
        [](const auto& mutation) { return mutation.kind == detail::Mutation::document_replacement; });
    history.state = before;
    history.ranges = ranges;
    undo_.push_back(std::move(history));
    redo_.pop_back();
    trim_history();
    Snapshot after = std::move(restored);
    current_.store(after);
    publish_ranges(ranges);
    notify({before, after, replaced}, listeners);
    return true;
}

bool Document::can_undo() const { check_owner(); return !undo_.empty(); }
bool Document::can_redo() const { check_owner(); return !redo_.empty(); }
std::string Document::undo_label() const { check_owner(); return undo_.empty() ? "" : undo_.back().label; }
std::string Document::redo_label() const { check_owner(); return redo_.empty() ? "" : redo_.back().label; }
void Document::clear_history() { check_write(); undo_.clear(); redo_.clear(); merge_group_ = 0; }

namespace {
// Map one endpoint through an operation. Reversed split/join preserves paragraph
// identity; deletion collapses endpoints, while history retains exact originals.
Anchor transform(Anchor anchor, detail::Mutation mutation, bool forward) noexcept {
    using M = detail::Mutation;
    if (mutation.kind == M::document_replacement) return anchor;
    if (mutation.kind == M::text_transform) {
        if (anchor.position.paragraph != mutation.paragraph) return anchor;
        const auto& map = *mutation.boundaries;
        const auto next = std::upper_bound(map.begin(),map.end(),anchor.position.byte_offset,
            [forward](std::size_t value,const auto& pair) { return value < (forward ? pair.first : pair.second); });
        const auto& prior = *std::prev(next);
        anchor.position.byte_offset = forward ? prior.second+(anchor.position.byte_offset-prior.first)
            : prior.first+(anchor.position.byte_offset-prior.second);
        return anchor;
    }
    if (mutation.kind == M::remove) {
        if (forward && anchor.position.paragraph == mutation.paragraph)
            anchor.position = {mutation.second, mutation.offset};
        return anchor;
    }
    if (!forward) {
        if (mutation.kind == M::insert) mutation.kind = M::erase;
        else if (mutation.kind == M::erase) mutation.kind = M::insert;
        else if (mutation.kind == M::split) mutation.kind = M::join;
        else if (mutation.kind == M::join) mutation.kind = M::split;
        else if (anchor.position.paragraph == mutation.paragraph) {
            anchor.position = {mutation.second, mutation.offset};
            return anchor;
        }
    }
    auto& p = anchor.position;
    if (mutation.kind == M::join && p.paragraph == mutation.second) {
        p = {mutation.paragraph, mutation.offset + p.byte_offset};
    } else if (p.paragraph == mutation.paragraph) {
        const bool follows = p.byte_offset > mutation.offset ||
            (p.byte_offset == mutation.offset && anchor.affinity == Affinity::after);
        if (mutation.kind == M::insert && follows) p.byte_offset += mutation.count;
        else if (mutation.kind == M::erase && p.byte_offset > mutation.offset)
            p.byte_offset -= std::min(p.byte_offset - mutation.offset, mutation.count);
        else if (mutation.kind == M::split && follows)
            p = {mutation.second, p.byte_offset - mutation.offset};
    }
    return anchor;
}
}

// Validate against one current immutable state. Registrations are view metadata:
// they do not change content revision, dirty state or the undo stack.
LiveRange Document::track(TextRange range) {
    check_write();
    const auto state = snapshot();
    for (const auto anchor : {range.first, range.last}) {
        const auto& paragraph=find_paragraph(*state,anchor.position.paragraph);
        check_boundary(paragraph.text,anchor.position.byte_offset);
        if (anchor.affinity != Affinity::before && anchor.affinity != Affinity::after)
            throw std::invalid_argument("Unknown range affinity");
    }
    if (paragraph_story(*state, range.first.position.paragraph) != paragraph_story(*state, range.last.position.paragraph))
        throw std::invalid_argument("Tracked range endpoints must belong to the same story");
    std::erase_if(ranges_, [](const auto& range) { return range.expired(); });
    auto tracked = std::make_shared<detail::RangeState>();
    tracked->value = range;
    ranges_.push_back(tracked);
    return LiveRange(std::move(tracked));
}

// Prepare all endpoint changes before committing content/history. Exact saved
// endpoints take precedence on undo/redo; newly registered ranges use inverse maps.
std::vector<detail::RangeRestore> Document::prepare_ranges(
    const std::vector<detail::Mutation>& mutations,
    const std::vector<detail::RangeRestore>& saved, bool forward) {
    std::vector<detail::RangeRestore> result;
    for (const auto& weak : ranges_) {
        const auto range = weak.lock();
        if (!range) continue;
        auto after = range->value;
        if (forward) {
            for (const auto& mutation : mutations) {
                after.first = transform(after.first, mutation, true);
                after.last = transform(after.last, mutation, true);
            }
        } else {
            for (auto i = mutations.rbegin(); i != mutations.rend(); ++i) {
                after.first = transform(after.first, *i, false);
                after.last = transform(after.last, *i, false);
            }
        }
        for (const auto& restore : saved) {
            if (restore.range.lock() == range) {
                after = forward ? restore.after : restore.before;
                break;
            }
        }
        result.push_back({range, range->value, after});
    }
    return result;
}

void Document::publish_ranges(const std::vector<detail::RangeRestore>& ranges) noexcept {
    for (const auto& update : ranges)
        if (const auto range = update.range.lock()) range->value = update.after;
}

// Weak records avoid retaining widgets; expired subscriptions are pruned here.
Connection Document::observe(Callback callback, void* context) {
    check_owner();
    if (!callback) throw std::invalid_argument("Observer callback is null");
    std::erase_if(observers_, [](const auto& observer) { return observer.expired(); });
    auto observer = std::make_shared<detail::Observer>(detail::Observer{callback, context});
    observers_.push_back(observer);
    return Connection(std::move(observer));
}

} // namespace turjan
