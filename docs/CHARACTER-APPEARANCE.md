# Character appearance and editing flow

SDK 0.5 keeps UTF-8 text and immutable character spans as the single authority.
Resolved CharacterStyle, optional CharacterFormatPatch and mixed CharacterFormatState
carry family/size/B/I, underline/strike, text/highlight/underline RGB, script position,
shadow, outline, emboss, engrave, small/all caps and hidden text. Automatic underline
ink follows effective text ink; automatic highlight means no fill. Absence differs
from explicit false/none/automatic. Conflicting caps and opposing relief reject.

User action -> TextEditor -> atomic Document edit -> canonical span splitting and
coalescing -> snapshot/history -> layout Item/Segment -> retained PlacedRun -> common
PageRenderer RGB/PDF. Caret typing is local until insertion. Complete typing patches,
clear, inherited definitions, split/join and undo retain every property.

Underline enum values 0-2 retain their legacy meaning; values 3-17 add word-only,
heavy, dotted/dashed/dash-dot and wave/double-wave profiles. Strike permits only
none/single/double. Exact HarfBuzz face metrics place decoration geometry shared by
RGB/PDF and conservative ink bounds. Word-only omits Unicode separator clusters.
Tabs and collapsed trailing spaces remain outside underline/highlight coverage.

Caps display uses utf8proc simple uppercase scalars, feeding HarfBuzz the original
byte cluster IDs. Original text, bookmarks, fields and selections are unchanged.
Small capitals use deterministic synthetic uppercase at 80% size for lowercase
graphemes; original capitals remain full size. This is not font-designed OpenType
smcp/c2sc or locale/context/multi-scalar casing. Scripts retain the initial 65%
size, -35%/+20% baseline policy rather than font-specific Word metrics.

Hidden text retains zero-width logical carets/clusters, but contributes no painted
runs or glyph metrics in the default view/PDF. Paragraph structure and break controls
remain structural. A show-hidden editing/printing policy is not implemented here.
Search and canonical text still retain hidden content; default PDF omits it.

Shadow/opposing relief use offset glyph paths. Outline fills the glyph interior
with the page/highlight background and draws a contour. These are explicit initial
paint profiles, not Word pixel matching or floating-object compositing. PDF emits
the authored Unicode text once; Cairo uses ActualText for ambiguous glyph mappings.
Poppler validates original extraction; pypdf alone ignores those ActualText spans.
Selection override suppresses authored paint effects. Ink bounds include stroke,
wave and shadow/relief extents for clipped repaint.

The separate selected-text CaseChange commands still edit canonical text using an
invertible sparse UTF-8 length map. Bookmarks, fields, spans and old/late tracked
ranges retain their logical positions through conversion, undo and redo. Display
caps do not invoke those editing commands.

Public structures grew: rebuild all static consumers against SDK 0.5. Core remains
independent of FLTK/Cairo/HarfBuzz; optional shaping/render targets reuse utf8proc,
HarfBuzz and Cairo. Host recovery belongs outside the engine. Typelior conditionally
uses bounded payload v6 for these additions while preserving v1-v5 readers and
legacy-only encodings. SQLite schema is unchanged.

Typelior owns synthetic command/history, mixed/cancel, inheritance, recovery and
pinned-font output fixtures. No Word, DOCX, locale, accessibility, non-Windows or
performance parity is claimed. Independent paint-run kerning/ligatures, advanced
OpenType, richer visibility and named character styles remain open.

See [API](../API.md), [layout](LAYOUT.md) and
[decision](../../FLTK/fltk-writer/docs/adr/054-word-font-tab-and-canonical-effects.md).

## Book character typography, SDK 0.6

Tracking, horizontal scale, manual baseline position and kerning policy/threshold now participate in canonical styles, mixed selection, typing/history and common wrap/caret/ink/PDF geometry. Defaults preserve prior rendering; rebuild static consumers. See [properties, flow, limits and qualification](BOOK-TYPOGRAPHY.md). Typelior conditionally stores these additions in v7 payloads; SQLite remains a host concern.
