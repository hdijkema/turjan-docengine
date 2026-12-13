# Exact local paragraph publication

Private layout module; ParagraphLocations maps stable paragraph identities to
physical line segments in a complete immutable result. It retains indices, not
borrowed line/vector addresses. Generated fields, list markers, floating/note
objects, mixed sections, mirrored margins and multi-column flow remain on the
complete paginator. Inline pictures elsewhere do not affect a plain paragraph's
local measurement context.

patch_paragraph reuses the ordinary paragraph_lines shaping primitive and accepts
only bounded plain paragraphs with unchanged paragraph style and physical line
count, line height and baseline metrics. Body margins or canonical cell width and
padding provide the original context. All original page placements/clips remain;
the affected page payload detaches and receives fresh glyph/caret/source ranges.
Other pages remain shared. A null result requests general worker layout.

This path publishes a complete current-revision result, not a speculative glyph
overlay or stale offscreen source. Ordinary body line-count/flow changes resume the existing paginator through
LayoutFlow block checkpoints; unsupported dependencies retain the worker fallback. Full cold-layout equivalence and boundary
negative cases are required before delivery; this header does not promise a
universal latency bound.
