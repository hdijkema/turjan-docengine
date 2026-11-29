# Canonical story/block API

This header defines authored topology, not layout or an application-side graph.
DocumentState owns Story, Table and AnchoredObject vectors. Paragraph storage stays
an immutable allocation registry; ordered Story::blocks define document order.
Each story contains at least one direct paragraph and can also contain tables.
Each table owns row-major cell stories. Notes own one separate story; a first text
frame owns a text-box story and later frames share it through an acyclic chain.
Images currently carry attachment/geometry only; image assets are not implemented.

body_story is reserved ID zero. All allocated IDs use Document's existing global
monotonic allocator. Paragraph ID 1 and the old append-to-body API are preserved.
The zero content value on images means no child story, not ownership of the body.
Object attachments use collapsed, equally affinitized bookmarks so insertion cannot
turn them into accidental selected ranges. Unused anchors remain ordinary bookmarks.

find_* helpers return borrowed snapshot/draft values and throw out_of_range for an
unknown ID. References into an Edit draft expire on mutation/action return.
paragraph_story resolves direct ownership; a cell is distinct from its parent body.
validate_structure checks relationships without mutating state or constructing an
independent text model. It throws invalid_argument for malformed topology.

The source validator and Edit implementation have separate adjacent designs.
Typelior's canonical structure tests exercise this API through the public component.
Frame wrapping, table spans, rich review, image decoding and actual object layout
remain later features; the topology does not imply those are implemented.

Frame x/y offsets are twips from the anchor paragraph content-box origin, x-right/
y-down. This initial authored geometry has no page/margin-relative reference modes.
No positioned frame is produced until the later paragraph/object layout stage.
