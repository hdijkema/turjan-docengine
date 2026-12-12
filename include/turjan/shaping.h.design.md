# Headless directed-run shaping API

The optional turjan::shaping target uses HarfBuzz behind renderer-neutral C++
types. core/view consumers do not acquire a HarfBuzz dependency unless they request
this target. FontFace copies exact supplied bytes and face index; it never resolves
a system family, invents a substitute, or borrows the caller's mutable storage.
Copies share immutable native font-face data. The borrowed bytes() view remains
valid with that FontFace's shared backing; moved-from handles are only assignable/
destructible. Each shaping call creates its own mutable native font/buffer.

shape_run consumes one explicit direction/script/language/font run and positive
twip size. It returns owned original UTF-8, glyphs in visual order, logical byte
cluster offsets, logical grapheme boundaries and physical advance/offset/extent
values. Descenders retain the font's negative y-up sign. Missing glyph zero is
reported through unique logical missing_clusters, requiring the future font-plan
adapter to choose/diagnose fallback explicitly.

The result retains FontFace, so a drawing/export worker can use the exact same
font input after source buffers or a layout caller have disappeared. No FLTK,
Cairo, pixel size, document mutation or mutable global cache enters this API.

This is a first production adapter, not a paragraph layout engine. Paragraph bidi,
script itemization, font fallback, variable coordinates/features, tabs/soft breaks,
line breaking, caret geometry and pagination remain the next 3.1 tasks. LF/TAB are
rejected rather than shaped as meaningless ordinary glyphs. Tests are in Typelior
and consume an installed shaping package with a hash-pinned font.

ShapedGlyph now also retains GDEF ligature caret positions in physical twips,
relative to its glyph origin. The optional layout component maps those positions
to grapheme geometry and explicitly labels approximate fallback when unusable.
The directed-run API still does not compute paragraph lines or user hit geometry.

## Variable design coordinates

FontVariation is an OpenType big-endian tag plus finite design-space value.
The three-argument FontFace constructor copies a unique, known, in-range axis list
with the exact font bytes/index; invalid coordinates throw. The original constructor
delegates with no overrides. variations() returns an immutable borrowed span valid
for the owning FontFace lifetime. Static consumers require SDK 0.3.1; no authored
document/persistence property is added by this resource-only representation.

## Explicit fallback effects, SDK 0.3.2

FontSynthesis contains bold/italic flags. The four-argument constructor owns them
with the exact bytes/index/axes; synthesis() returns a value. Previous constructors
delegate with effects disabled, so existing real-face behavior is retained. The
host resolves real faces first and enables only missing requested effects. Flags
belong to immutable resources, not new authored document/persistence fields. The
same face copy drives worker shaping, bounds and both output backends.

## Character appearance, SDK 0.4

ShapedRun adds exact-face/variation underline/strike positions and thicknesses
in twips. These output structures change experimental ABI; rebuild SDK 0.4 clients.

## Font tab and effect delivery (2026-12-01)

RunProperties.uppercase requests Unicode simple display mapping while ShapedRun.text,
grapheme positions and glyph clusters retain original UTF-8 bytes. It does not mutate
document text, bookmarks or tracked positions. This is not language-sensitive or
multi-scalar casing. SDK 0.5 consumers must rebuild.

## Book typography, SDK 0.6

RunProperties accepts independent horizontal scale/tracking and optional kern override. trailing_tracking is supplied by layout for a following visible run on the line. Shaped geometry remains physical and owns its exact fonts/text; no OS/DPI state enters shaping.

See [complete contract](../../docs/BOOK-TYPOGRAPHY.md).


## Explicit ligature policy (2026-12-09)

RunProperties appends the requested LigatureMode. shape_run consumes it without rewriting UTF-8 text or byte clusters; required script features are untouched. Invalid values throw. Tracking continues to suppress optional ligatures. SDK 0.26 aggregates require rebuilt consumers.


## Large-document increment (SDK 0.40)

FontFace shares a fully configured immutable HarfBuzz font. Per-call mutable buffers remain independent; callers still select explicit resources, variation and synthetic-face policy.
