# Font/shaping boundary for the next layout increment

Status: the immutable-font/directed-run subset is now implemented in the optional
shaping/layout targets; discovery and advanced font policy below remain design work.
Current style family strings remain requests; core/view dependencies are unchanged.

## Authored and resolved identities

Keep the authored family/weight/italic/size request in the document. A resolved
layout input must separately identify font bytes by content hash, face index and
explicit variation coordinates/features. Two files with the same family name are
not interchangeable test inputs. Record chosen fallback faces and missing coverage;
never call a capture comparable merely because a requested family matches.

For deterministic fixtures the host supplies exact font bytes. A future platform
font-discovery adapter can propose faces, but canonical layout receives a resolved
font plan. It must not silently use FLTK's screen-font choice. Missing font/glyph
results must be visible to the host and to interchange loss diagnostics.

## Metrics, shaping and drawing

The first experiment uses HarfBuzz native OpenType metrics in font design units.
Convert positioned output into physical layout units from authored size and UPEM;
viewport zoom/pixel density may change drawing but cannot change line/page breaks.
FreeType reads the same font bytes for rasterization and independent nominal-metric
verification. An FT pixel size/hinting decision does not redefine HB advances.

A shaper consumes one explicitly directed script/style/font run and returns glyph
IDs, UTF-8 byte clusters, advances and offsets. Paragraph bidi, script itemization,
font fallback, line breaking and discretionary hyphenation remain separate owning
steps; hb_buffer_guess_segment_properties is not a mixed-paragraph bidi algorithm.
Cluster offsets are not caret positions. User navigation must respect grapheme
boundaries, ligature geometry and logical/visual ordering as appropriate.

The production display/export list must use those exact glyph placements. A PDF
adapter must retain text-to-glyph associations for ligatures and complex scripts,
embed permitted font subsets and supply correct Unicode extraction. Outline-only
vector output is useful for graphics but does not satisfy that text contract.

## Lifetime and worker boundary

Immutable input snapshots may retain font bytes across background layout/export.
Use worker-owned mutable font/raster contexts; do not concurrently resize one
FT_Face or share mutable layout buffers. A result belongs to one document revision,
font plan and layout profile. Publish only after checking those inputs still match;
stale results cannot replace geometry for a newer revision or font substitution.

The headless shaped-run adapter and basic explicit bindings are now proven.
No cache framework is introduced yet. Cache/eviction policies follow
measured workloads and must preserve snapshots still used by other workers.

## Qualification still required

The small probe does not establish Arabic/Indic/emoji/variable-font correctness,
paragraph bidi, fallback, full raster quality, PDF export, platform portability or
Word equivalence. Add pinned fonts and source-backed cases for those separately.
Confirm FreeType's auto-hint integration policy before using hinted screen text;
the minimal probe disables FT's HarfBuzz dependency and tests unhinted rasterization.

## Qualified phase 2 updates

Unicode versions are aligned on 18.0.0 by ADR-025. The bounded positioned-output
proof now checks embedded-font PDF and image agreement (ADR-026); this narrows the
PDF uncertainty above without establishing general complex-script/fallback behavior.
The probe owns FT faces/font bytes for as long as Cairo caches may retain them.

## Implemented directed-run boundary

The optional [shaping API](../include/turjan/shaping.h.design.md) now realizes
the immutable-byte/worker-local-buffer part of this contract. It accepts an explicit
font face and directed script run and returns twip glyph/cluster metrics. A family
resolver/font plan, variation axes, paragraph itemization, fallback and caches are
still unimplemented. Missing clusters are explicit output. See ADR-021 and the
installed Typelior shaping scenarios for bounded qualification.

## Implemented resource generations and variable instances (2026-12-01)

Explicit family/B/I plans, Latin fallback and ordinary canonical PDF output are now
implemented. SDK 0.3.1 additionally retains validated fvar coordinates in FontFace
and applies them in HarfBuzz and FreeType/Cairo. LayoutSession.set_fonts replaces
immutable resources without a document edit; resource generation joins snapshot
identity as a publication guard. Earlier fixed-resource/variation limitations
above describe historical probe stages.

Typelior now owns [Windows installed-font discovery](../../FLTK/typelior/docs/FONTS.md).
The engine itself retains no OS lookup, DirectWrite, FLTK or persistence dependency.
Pinned fixtures remain pinned; synthetic Windows qualification separately checks
four real Arial faces and an explicit Bahnschrift weight instance. Independent
Poppler-vs-production raster mean errors were 0.419/255 and 0.255/255 respectively.
This does not qualify every font, embedding permission, script or operating system.
See [ADR-045](../../FLTK/fltk-writer/docs/adr/045-system-fonts-and-style-preview.md).

## Missing style fallback, SDK 0.3.2

FontFace now retains optional FontSynthesis bold/italic flags alongside bytes,
index and axes. The host prefers real matching faces and enables only missing
effects. HarfBuzz receives explicit embolden/slant; render.cpp shares bold ink and
the italic font matrix between bounds/RGB/PDF. This extends resource inputs only,
without toolkit/OS/persistence dependencies. See
[ADR-046](../../FLTK/fltk-writer/docs/adr/046-missing-font-style-synthesis.md) and
[API](../API.md#missing-face-synthesis-sdk-032) for behavior and qualification.
