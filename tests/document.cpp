// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include "turjan/text_editor.h"
#include <atomic>
#include <iostream>
#include <latch>
#include <stdexcept>
#include <thread>
#include <algorithm>
#include <cstddef>

using namespace turjan;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

// Fail also in Release builds, and require the intended exception category.
template<class Exception, class Action>
void rejects(Action action) {
    try { action(); }
    catch (const Exception&) { return; }
    throw std::runtime_error("Expected exception was not raised");
}

// Paragraph boundaries and soft line breaks remain different semantic objects.
void unicode_and_atomicity() {
    Document doc;
    const auto empty = doc.snapshot();
    const auto id = empty->paragraphs.front()->id;
    doc.edit("Write", [&](Edit& edit) { edit.insert({id, 0}, "Héllo\n世界"); });
    const auto before = doc.snapshot();
    require(before->paragraphs.size() == 1, "LF became a paragraph break");
    require(before->paragraphs.front()->text == "Héllo\n世界", "UTF-8 changed");
    require(empty->paragraphs.front()->text.empty(), "Old snapshot was mutated");
    rejects<std::invalid_argument>([&] {
        doc.edit("Abort", [&](Edit& edit) {
            edit.insert({id, 0}, "temporary");
            edit.insert({id, 10}, std::string("\xC0\xAF", 2));
        });
    });
    require(doc.snapshot() == before, "Failed batch published partial text");
    require(doc.undo_label() == "Write", "Failed batch entered history");
    rejects<std::invalid_argument>([&] {
        doc.edit("Split codepoint", [&](Edit& edit) { edit.split_paragraph({id, 2}); });
    });
    rejects<std::invalid_argument>([&] {
        doc.edit("CR", [&](Edit& edit) { edit.insert({id, 0}, "\r"); });
    });
    rejects<std::invalid_argument>([&] {
        doc.edit("NUL", [&](Edit& edit) { edit.insert({id, 0}, std::string("a\0b", 3)); });
    });
    require(!doc.edit("Empty", [&](Edit& edit) { edit.insert({id, 0}, ""); }), "No-op committed");
    require(doc.snapshot() == before, "No-op changed revision");
}

// Snapshots share untouched paragraphs; split/join and history preserve identity.
void sharing_and_history() {
    Document doc(2);
    ParagraphId second = 0;
    doc.edit("Seed", [&](Edit& edit) {
        edit.insert({1, 0}, "first");
        second = edit.append_paragraph("second");
    });
    const auto original = doc.snapshot();
    doc.edit("Prefix", [&](Edit& edit) { edit.insert({1, 0}, "new "); });
    require(doc.snapshot()->paragraphs[0] != original->paragraphs[0], "Changed paragraph not copied");
    require(doc.snapshot()->paragraphs[1] == original->paragraphs[1], "Untouched paragraph not shared");
    const auto edited_revision = doc.snapshot()->revision;
    require(doc.undo(), "Undo unavailable");
    require(doc.snapshot()->revision > edited_revision, "Undo reused a revision");
    require(doc.snapshot()->paragraphs[0] == original->paragraphs[0], "Undo did not restore snapshot text");
    require(doc.redo(), "Redo unavailable");
    require(doc.snapshot()->paragraphs[0]->text == "new first", "Redo text differs");
    ParagraphId trailing = 0;
    doc.edit("Split", [&](Edit& edit) { trailing = edit.split_paragraph({1, 4}); });
    require(doc.snapshot()->paragraphs[1]->id == trailing, "Split paragraph order wrong");
    doc.edit("Join", [&](Edit& edit) { edit.join_paragraphs(1, trailing); });
    require(doc.snapshot()->paragraphs[0]->text == "new first", "Join text differs");
    require(doc.snapshot()->paragraphs[1]->id == second, "Join lost adjacent identity");
    require(doc.undo() && doc.undo() && !doc.undo(), "History limit not enforced");
    ParagraphId aborted = 0;
    rejects<std::runtime_error>([&] {
        doc.edit("Aborted identity", [&](Edit& edit) {
            aborted = edit.append_paragraph("temporary");
            throw std::runtime_error("Abort batch");
        });
    });
    ParagraphId branch = 0;
    doc.edit("Branch", [&](Edit& edit) { branch = edit.append_paragraph("branch"); });
    require(branch > trailing && branch > aborted, "An undone/aborted paragraph ID was reused");
    require(!doc.can_redo(), "New branch retained redo");
    doc.clear_history();
    require(!doc.can_undo() && !doc.can_redo(), "History cleanup failed");
}

struct Listener {
    Document* document;
    Connection* disconnect = nullptr;
    int calls = 0;
    bool published = true;
    bool reentrant_rejected = false;
};

// Exercise recipient destruction and reentrant commands during real notification.
void receive(void* context, const Change& change) noexcept {
    auto& listener = *static_cast<Listener*>(context);
    ++listener.calls;
    listener.published = listener.published && listener.document->snapshot() == change.after;
    if (listener.disconnect) *listener.disconnect = Connection{};
    try { listener.document->undo(); }
    catch (const std::logic_error&) { listener.reentrant_rejected = true; }
    catch (...) { listener.published = false; }
}

// Cancelling another view during notification must suppress its pending callback.
void notifications() {
    Document doc;
    Listener first{&doc};
    Listener second{&doc};
    auto a = doc.observe(receive, &first);
    auto b = doc.observe(receive, &second);
    first.disconnect = &b;
    doc.edit("Write", [&](Edit& edit) { edit.insert({1, 0}, "hello"); });
    require(first.calls == 1 && second.calls == 0, "Disconnected recipient was called");
    require(first.published && first.reentrant_rejected, "Observer saw invalid command state");
    a = Connection{};
    doc.undo();
    require(first.calls == 1, "Expired recipient was retained");
}

// A background AI result cannot overwrite intervening typing, including after undo.
void asynchronous_proposals() {
    Document doc;
    const auto request = doc.snapshot();
    doc.edit("User typing", [&](Edit& edit) { edit.insert({1, 0}, "user"); });
    bool invoked = false;
    rejects<RevisionConflict>([&] {
        doc.edit(request->revision, "AI proposal", [&](Edit& edit) {
            invoked = true;
            edit.insert({1, 0}, "stale proposal");
        });
    });
    require(!invoked && doc.snapshot()->paragraphs[0]->text == "user", "Stale AI action ran");
    doc.undo();
    rejects<RevisionConflict>([&] {
        doc.edit(request->revision, "Old request", [](Edit&) {});
    });
    const auto refreshed = doc.snapshot();
    doc.edit(refreshed->revision, "Accepted AI suggestion", [&](Edit& edit) {
        edit.insert({1, 0}, "suggestion");
        edit.append_paragraph("second suggestion");
    });
    require(doc.undo_label() == "Accepted AI suggestion", "Proposal lost grouped history label");
    doc.undo();
    require(doc.snapshot()->paragraphs.size() == 1 && doc.snapshot()->paragraphs[0]->text.empty(),
            "AI proposal was not undone as one action");
}

// Workers may retain/read immutable states; document commands stay on one owner.
void snapshot_threads() {
    Document doc;
    std::atomic<bool> done = false;
    std::atomic<bool> valid = true;
    std::latch ready(1);
    std::thread reader([&] {
        std::uint64_t revision = 0;
        const auto initial = doc.snapshot();
        if (initial->paragraphs.size() != 1) valid = false;
        ready.count_down();
        while (!done.load()) {
            const auto snapshot = doc.snapshot();
            if (snapshot->revision < revision || snapshot->paragraphs.size() != 1) valid = false;
            revision = snapshot->revision;
        }
        try { doc.edit("Wrong thread", [](Edit&) {}); valid = false; }
        catch (const std::logic_error&) {}
        catch (...) { valid = false; }
    });
    ready.wait();
    for (int i = 0; i < 100; ++i)
        doc.edit("Typing", [&](Edit& edit) { edit.insert({1, 0}, "x"); });
    done = true;
    reader.join();
    require(valid.load(), "Concurrent snapshot or owner-thread contract failed");
    require(doc.snapshot()->paragraphs[0]->text.size() == 100, "Owner edits were lost");
}

// Combining marks, emoji modifiers/ZWJ and regional indicators are navigated as
// extended clusters, while storage positions remain explicitly UTF-8 bytes.
void graphemes() {
    require(std::string_view(unicode_version()) == "18.0.0", "Unexpected Unicode data version");
    require(grapheme_boundaries("") == std::vector<std::size_t>{0}, "Empty graphemes");
    require(grapheme_boundaries("e\xCC\x81!") == std::vector<std::size_t>{0, 3, 4}, "Combining cluster split");
    const std::string family = "\xF0\x9F\x91\xA9\xF0\x9F\x8F\xBD\xE2\x80\x8D\xF0\x9F\x92\xBB";
    require(grapheme_boundaries(family) == std::vector<std::size_t>{0, family.size()}, "Emoji cluster split");
    require(grapheme_boundaries("\xF0\x9F\x87\xB3\xF0\x9F\x87\xB1\xF0\x9F\x87\xA7\xF0\x9F\x87\xAA") == std::vector<std::size_t>{0, 8, 16}, "Flag pairing wrong");
    rejects<std::invalid_argument>([] { grapheme_boundaries("\xFF"); });
}

// Independent view ranges move through compound edits; undo restores endpoints
// inside deleted text, which cannot be reconstructed from a collapsed caret alone.
void live_ranges() {
    Document doc;
    doc.edit("Seed", [](Edit& e) { e.insert({1, 0}, "abcdef"); });
    doc.clear_history();
    auto selection = doc.track({{{1, 2}}, {{1, 5}}});
    auto before = doc.track({{{1, 2}, Affinity::before}, {{1, 2}, Affinity::before}});
    doc.edit("Prefix", [](Edit& e) { e.insert({1, 2}, "XY"); });
    require(selection.value().first.position.byte_offset == 4, "Range lost logical text");
    require(before.value().first.position.byte_offset == 2, "Insertion affinity ignored");
    const auto snapshot = doc.snapshot();
    rejects<std::runtime_error>([&] {
        doc.edit("Abort", [](Edit& e) { e.erase(1, 0, 8); throw std::runtime_error("abort"); });
    });
    require(doc.snapshot() == snapshot && selection.value().first.position.byte_offset == 4,
            "Aborted edit moved ranges");
    doc.edit("Delete", [](Edit& e) { e.erase(1, 1, 8); });
    require(selection.value().first.position.byte_offset == 1, "Deleted range did not collapse");
    doc.undo();
    require(selection.value().first.position.byte_offset == 4 && selection.value().last.position.byte_offset == 7,
            "Undo lost deleted endpoints");
    doc.redo();
    require(selection.value().last.position.byte_offset == 1, "Redo did not collapse");
    doc.undo();
    ParagraphId trailing = 0;
    doc.edit("Split", [&](Edit& e) { trailing = e.split_paragraph({1, 3}); });
    require(selection.value().first.position.paragraph == trailing &&
            selection.value().first.position.byte_offset == 1, "Split did not transfer range");
    auto late = doc.track({{{trailing, 2}}, {{trailing, 2}}});
    doc.undo();
    require(late.value().first.position.paragraph == 1 && late.value().first.position.byte_offset == 5,
            "Undo did not map newly created range");
    doc.redo();
    require(late.value().first.position.paragraph == trailing, "Redo lost late range");
    doc.edit("Join", [&](Edit& e) { e.join_paragraphs(1, trailing); });
    require(selection.value().first.position.paragraph == 1 &&
            selection.value().first.position.byte_offset == 4, "Join lost range position");
    doc.undo();
    require(selection.value().first.position.paragraph == trailing, "Undo join lost identity");
    rejects<std::out_of_range>([&] { doc.track({{{999, 0}}, {{1, 0}}}); });
    auto detached = [] {
        Document temporary;
        return temporary.track({{{1, 0}}, {{1, 0}}});
    }();
    require(detached.value().first.position.paragraph == 1, "Range retained dangling Document");
}

// Late handles need inverse mapping and then exact redo restoration, including
// paragraphs which disappear entirely on undo. Tracking itself is not history.
void late_ranges_and_threads() {
    Document doc;
    doc.edit("Append", [](Edit& e) { e.append_paragraph("new"); });
    auto late = doc.track({{{2, 1}}, {{2, 2}}});
    const auto revision = doc.snapshot()->revision;
    require(doc.undo_label() == "Append", "Tracking polluted history");
    doc.undo();
    require(late.value().first.position.paragraph == 1 && late.value().first.position.byte_offset == 0,
            "Undo append left a dangling endpoint");
    doc.redo();
    require(late.value().first.position.paragraph == 2 && late.value().first.position.byte_offset == 1 &&
            late.value().last.position.byte_offset == 2, "Redo append lost late endpoint");
    require(doc.snapshot()->revision > revision, "History revision regressed");
    bool rejected = false;
    std::thread worker([&] {
        try { late.value(); }
        catch (const std::logic_error&) { rejected = true; }
    });
    worker.join();
    require(rejected, "Live range allowed an unsynchronized read");
    rejects<std::logic_error>([&] {
        doc.edit("Track inside draft", [&](Edit&) { doc.track({{{1, 0}}, {{1, 0}}}); });
    });
    auto at_end = doc.track({{{2, 3}}, {{2, 3}}});
    doc.clear_history();
    doc.edit("Combine", [](Edit& e) {
        e.insert({2, 0}, "x");
        e.erase(2, 1, 3);
        auto trailing = e.split_paragraph({2, 1});
        e.join_paragraphs(2, trailing);
    });
    require(at_end.value().first.position.byte_offset == 2, "Compound operations mapped out of order");
    doc.undo();
    require(at_end.value().first.position.byte_offset == 3, "Compound undo failed");
}

// Physical inputs and resolved provenance survive snapshots, split/join and undo.
void style_inputs() {
    Document doc;
    const auto initial = doc.snapshot();
    ParagraphStyle heading;
    heading.name = "Heading 1";
    heading.character.size = 320;
    heading.character.bold = true;
    heading.character_origin = StyleOrigin::named_style;
    heading.layout_origin = StyleOrigin::direct;
    heading.layout.space_after = 240;
    heading.layout.tabs = {720, 1440};
    heading.layout.page_break_before = true;
    heading.layout.keep_with_next = true; heading.layout.keep_lines = true; heading.layout.widow_control = true;
    auto page = initial->page;
    page.width = 7824;
    page.height = 12529;
    ParagraphId second = 0;
    doc.edit("Format", [&](Edit& e) {
        e.insert({1, 0}, "one\ttwo\nthree");
        e.set_style(1, heading);
        e.set_page(page);
        second = e.split_paragraph({1, 4});
    });
    require(doc.snapshot()->paragraphs[1]->style == heading, "Split lost style provenance");
    require(doc.snapshot()->page == page && initial->page != page, "Page inputs mutated old state");
    require(!doc.edit("Same", [&](Edit& e) { e.set_style(second, heading); e.set_page(page); }),
            "Equal formatting committed");
    auto invalid = heading;
    invalid.layout.tabs = {720, 720};
    rejects<std::invalid_argument>([&] { doc.edit("Bad tabs", [&](Edit& e) { e.set_style(1, invalid); }); });
    auto bad_page = page;
    bad_page.margin_left = 2147483647;
    bad_page.margin_right = 2147483647;
    rejects<std::invalid_argument>([&] { doc.edit("Bad page", [&](Edit& e) { e.set_page(bad_page); }); });
    doc.undo();
    require(doc.snapshot()->page == initial->page && doc.snapshot()->paragraphs[0]->style == initial->paragraphs[0]->style,
            "Undo did not restore style/page");
    doc.redo();
    require(doc.snapshot()->paragraphs[1]->style == heading, "Redo lost formatting");
}

// Build a minimal valid graph whose every allocated identity starts at first_id.
DocumentCheckpoint single_paragraph_checkpoint(ObjectId first_id, const char* text) {
    auto state = std::make_shared<DocumentState>();
    state->revision = 0;
    state->paragraphs.push_back(std::make_shared<const Paragraph>(Paragraph{first_id, text}));
    state->stories.push_back({body_story, StoryKind::body, 0, {{BlockKind::paragraph, first_id}}});
    return {state, first_id + 1};
}

// A whole-document replacement is one atomic, exactly undoable edit that never reuses IDs.
void replace_whole_document() {
    Document doc;
    doc.edit("Seed", [](Edit& e) {
        e.insert({1, 0}, "old text");
        e.append_paragraph("second");
    });
    auto selection = doc.track({{{2, 3}}, {{2, 3}}});
    const auto previous = doc.snapshot();
    const auto frontier = doc.checkpoint().next_id;

    struct Events { int replaced = 0, ordinary = 0; } events;
    auto connection = doc.observe([](void* context, const Change& change) noexcept {
        auto& events = *static_cast<Events*>(context);
        if (change.document_replaced) ++events.replaced; else ++events.ordinary;
    }, &events);

    rejects<std::invalid_argument>([&] {
        doc.edit("Too low", [&](Edit& e) { e.replace_document(single_paragraph_checkpoint(frontier - 1, "x")); });
    });
    require(doc.snapshot() == previous, "Rejected replacement changed the document");
    auto invalid = single_paragraph_checkpoint(frontier, "bad");
    auto broken = std::make_shared<DocumentState>(*invalid.state);
    broken->paragraphs.front() = std::make_shared<const Paragraph>(Paragraph{frontier, std::string("a\0b", 3)});
    invalid.state = broken;
    rejects<std::invalid_argument>([&] {
        doc.edit("Invalid text", [&](Edit& e) { e.replace_document(invalid); });
    });
    require(doc.snapshot() == previous && doc.undo_label() == "Seed", "Invalid graph entered history");

    const auto imported = single_paragraph_checkpoint(frontier + 5, "new text");
    require(doc.edit("Replace", [&](Edit& e) { e.replace_document(imported); }), "Replacement did not commit");
    require(doc.snapshot()->paragraphs.size() == 1 && doc.snapshot()->paragraphs.front()->text == "new text",
            "Replacement content missing");
    require(events.replaced == 1 && events.ordinary == 0, "Replacement notification missing or invalid import notified");
    require(doc.checkpoint().next_id == imported.next_id, "ID frontier did not advance to the imported graph");
    require(selection.value().first.position.paragraph == frontier + 5 &&
                selection.value().first.position.byte_offset == 0,
            "Tracked selection did not collapse to the new body");

    require(doc.undo(), "Replacement is not undoable");
    require(events.replaced == 2, "Undo did not report a document replacement");
    require(doc.snapshot()->paragraphs.size() == 2 && doc.snapshot()->paragraphs[1]->text == "second",
            "Undo did not restore the previous document");
    require(selection.value().first.position.paragraph == 2 && selection.value().first.position.byte_offset == 3,
            "Undo did not restore the tracked selection");
    require(doc.checkpoint().next_id == imported.next_id, "Undo reused identities");
    require(doc.redo() && doc.snapshot()->paragraphs.front()->text == "new text", "Redo lost the replacement");
    require(events.replaced == 3, "Redo did not report a document replacement");
    ParagraphId created = 0;
    doc.edit("After replacement", [&](Edit& e) { created = e.append_paragraph("fresh"); });
    require(created >= imported.next_id, "A later edit reused an imported identity");
    doc.undo();
    doc.redo();
    require(events.replaced == 3 && events.ordinary == 3, "Ordinary edit/undo/redo reported replacement");

    const auto group = doc.new_edit_group();
    doc.edit_grouped(group, "Grouped replacement", [&](Edit& edit) {
        edit.replace_document(single_paragraph_checkpoint(doc.checkpoint().next_id, "group"));
    });
    doc.edit_grouped(group, "Append to group", [&](Edit& edit) { edit.append_paragraph("tail"); });
    doc.undo();
    doc.redo();
    require(events.replaced == 6 && events.ordinary == 4, "Grouped history lost its replacement boundary");
}

// Published indexes must not survive as stale pointers in a mutable candidate.
void registry_indexes() {
    Document document;ParagraphId tail=0;
    document.edit("Indexed paragraphs",[&](Edit& edit) {edit.insert({1,0},"First");tail=edit.append_paragraph("Second");});
    const auto original=document.snapshot();auto candidate=std::make_shared<DocumentState>(*original);
    std::reverse(candidate->paragraphs.begin(),candidate->paragraphs.end());
    require(find_paragraph(*candidate,1).text=="First" && find_paragraph(*candidate,tail).text=="Second","Copied candidate used stale registry positions");
    Document imported({candidate,document.checkpoint().next_id});
    require(find_paragraph(*imported.snapshot(),tail).text=="Second" && paragraph_story(*imported.snapshot(),tail)==body_story,"Imported registry index changed source ownership");
    document.edit("Indexed deletion",[&](Edit& edit) {edit.join_paragraphs(1,tail);});
    document.undo();require(find_paragraph(*document.snapshot(),tail).text=="Second","Structural Undo retained stale index");
    require(find_paragraph(*original,tail).text=="Second","Later publication modified earlier index");
    // Reuse an exact state address after its first shared owner dies. A copied
    // index must not become valid merely because an allocator recycles memory.
    alignas(DocumentState) std::byte memory[sizeof(DocumentState)];
    auto destroy=[](DocumentState* state) {std::destroy_at(state);};
    auto sealed=std::shared_ptr<DocumentState>(std::construct_at(reinterpret_cast<DocumentState*>(memory),*original),destroy);
    detail::index_document(sealed);auto copy=*sealed;std::reverse(copy.paragraphs.begin(),copy.paragraphs.end());sealed.reset();
    auto reused=std::shared_ptr<DocumentState>(std::construct_at(reinterpret_cast<DocumentState*>(memory),copy),destroy);
    require(find_paragraph(*reused,1).text=="First" && find_paragraph(*reused,tail).text=="Second","Recycled state address revived a stale index");
}
// Copying a value must isolate later writes, including iterator rebasing and
// foreign checkpoints whose caller already holds a mutable borrowed reference.
void shared_values() {
    SharedVector<int> a{1,2,3};auto b=a;
    b.insert(b.cbegin()+1,9);b.erase(b.cbegin()+2);
    require(a==std::vector<int>{1,2,3} && b==std::vector<int>{1,9,3},"Shared vector iterator mutation leaked");
    auto state=std::make_shared<DocumentState>(*Document{}.snapshot());
    state->styles.push_back(NamedStyle{2,"test","Test"});
    auto& borrowed=state->styles.front();
    Document admitted({state,3});borrowed.name="Changed outside";
    require(admitted.snapshot()->styles.front().name=="Test","Foreign borrowed registry alias changed an admitted checkpoint");
}

// Copies retain unrelated reference blocks. Structural edits and mutable
// iterators still have ordinary value semantics across block boundaries.
void paragraph_blocks() {
    static_assert(std::random_access_iterator<ParagraphRegistry::iterator>);
    static_assert(std::random_access_iterator<ParagraphRegistry::const_iterator>);
    ParagraphRegistry original;
    for(std::size_t n=0;n<1025;++n) original.push_back(std::make_shared<const Paragraph>(Paragraph{n+1,"source"}));
    auto changed=original;
    require(std::addressof(std::as_const(original)[768])==std::addressof(std::as_const(changed)[768]),"Registry copy duplicated an unchanged block");
    changed[255]=std::make_shared<const Paragraph>(Paragraph{255,"replacement"});
    require(original[255]->text=="source" && changed[255]->text=="replacement","Paragraph reference write leaked into a snapshot");
    require(std::addressof(std::as_const(original)[768])==std::addressof(std::as_const(changed)[768]),"One reference write detached unrelated blocks");
    const auto inserted=original[512];changed.insert(changed.cbegin()+256,inserted);
    require(changed.size()==1026 && changed[256]==inserted && original.size()==1025,"Cross-block insertion changed the source registry");
    changed.erase(changed.cbegin()+256,changed.cbegin()+514);
    require(changed.size()==768 && original.size()==1025,"Cross-block erase changed source registry");
    auto reverse=original;std::reverse(reverse.begin(),reverse.end());
    require(reverse.front()==original.back() && reverse.back()==original.front(),"Mutable random-access iteration crossed a wrong block");
    auto moved=std::move(reverse);require(reverse.empty() && moved.size()==1025,"Moved registry has invalid remaining state");
    auto state=std::make_shared<DocumentState>(*Document{}.snapshot());auto& borrowed=state->paragraphs.front();
    Document admitted({state,2});borrowed=std::make_shared<const Paragraph>(Paragraph{1,"outside"});
    require(admitted.snapshot()->paragraphs.front()->text.empty(),"Borrowed paragraph reference changed admitted source");
}

// The controlled editor primitive keeps full metadata/history semantics. A peer
// normalizes selection during notification without reentrant range registration.
void inline_commands() {
    auto document=std::make_shared<Document>();
    document->edit("Source",[](Edit& edit) {edit.insert({1,0},"a\xcc\x81 bc");});
    TextEditor left(document),right(document);
    left.select({{{1,3}},{{1,3}}});right.select({{{1,3}},{{1,3}}});
    struct Observer {TextEditor* editor;std::size_t inline_events=0;} observer{&right};
    auto connection=document->observe([](void* data,const Change& change) noexcept {
        auto& value=*static_cast<Observer*>(data);value.inline_events+=change.inline_text==1;
        try {value.editor->normalize_selection();} catch(...) {std::terminate();}
    },&observer);
    const auto original=document->snapshot();left.insert("x");
    require(observer.inline_events==1 && right.selection().first.position.byte_offset==4,"Peer normalization or inline notification lost a grapheme position");
    validate_structure(*document->snapshot());
    require(document->undo() && document->snapshot()->paragraphs==original->paragraphs,"Inline command Undo lost the exact source");
    require(document->redo(),"Inline command Redo unavailable");validate_structure(*document->snapshot());
    const auto before=document->snapshot();
    rejects<std::invalid_argument>([&] {left.insert(std::string("a\0b",3));});
    require(document->snapshot()==before,"Invalid inline source committed");
}

// Text can invert an indexed bookmark extent through endpoint affinities.
// Such cross-range constraints still require complete graph validation.
void indexed_inline_validation() {
    auto state=std::make_shared<DocumentState>(*Document{}.snapshot());
    state->paragraphs.front()=std::make_shared<const Paragraph>(Paragraph{1,"abc"});
    state->bookmarks.push_back({2,"contents",{{{1,1},Affinity::after},{{1,1},Affinity::before}}});
    state->indexes.push_back({3,2,"TOC"});
    auto document=std::make_shared<Document>(DocumentCheckpoint{state,4});
    TextEditor editor(document);editor.select({{{1,1}},{{1,1}}});const auto before=document->snapshot();
    rejects<std::invalid_argument>([&] {editor.insert("x");});
    require(document->snapshot()==before,"Invalid indexed text change was published");
}
int main() {
    try {
        unicode_and_atomicity();
        graphemes();
        live_ranges();
        late_ranges_and_threads();
        style_inputs();
        sharing_and_history();
        notifications();
        asynchronous_proposals();
        snapshot_threads();
        replace_whole_document();
        registry_indexes();
        shared_values();
        paragraph_blocks();
        inline_commands();
        indexed_inline_validation();
        std::cout << "PASS graphemes/live ranges/style inputs, Unicode/atomicity, sharing/history, observers, AI revisions, snapshot threads, whole-document replacement\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
