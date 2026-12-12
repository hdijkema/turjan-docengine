# docx_internal.h

## Responsibility

Private conversion state and shared helpers. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

Context owns cancellation/report/theme resolution. Reader owns ZIP parts, XML lifetimes, unpublished DocumentState, fresh identity frontier, style/bookmark maps. Writer borrows a snapshot and owns generated XML/report state.

## API, ownership and failure behavior

XML handles remain inside Reader-owned documents; published data consists only of values. No shared mutable globals, document worker or GUI resources. Standalone imports allocate IDs from 2 and reserve 1 for the first body paragraph (`fixed_root`). With `DocxOptions::first_id` every ID, including that paragraph, is allocated from `first`; the one-million-object budget counts from `first`.

## Relationships and qualification

docx_package.cpp, docx_properties.cpp, docx_document.cpp, docx_tables.cpp. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.

## D2 correctness increment (SDK 0.20.2)

read_theme_color centralizes explicit-RGB fallback policy for run ink, underline, run shading and cell/border colors. Theme references with automatic or absent RGB are unsupported; partial import preserves that issue instead of claiming visual preservation. No theme palette resolver is introduced.

## Compatibility measurement context

Reader owns a transient compatibility_mode, default 12, and read_settings before
story/table conversion. It is not a DocumentState or recovery extension. The mode
selects a coverage report for percentage tables, not a second layout model.

## Hyperlink relationship boundary (2026-12-09)

external_hyperlink reads one namespaced external relationship as opaque target text and never fetches it. Writer owns a target-to-generated-rId map scoped to one export. Canonical ranges stay in paragraphs; no XML nodes or relationship pointers enter published source.


## Single-level lists (2026-12-09)

Reader owns numbering XML, unique instance/abstract indexes and used-instance-to-engine IDs. Reader::numbering resolves only applied level zero and applies level pPr before direct pPr. Writer::numbering generates the optional numbering part; no XML nodes escape the private converter.


## Explicit ligature policy (2026-12-09)

word2010 is the exact namespace for supported w14 ligature properties and attributes. It is not interchangeable with WordprocessingML main or a matching local tag in an unknown namespace.

## Note policy/appearance increment (2026-12-09)

Reader and Writer declare note_properties as conversion-local member functions
implemented in docx_notes.cpp. They reuse owned state, namespace helpers and
Context loss reporting; no public DOCX API or package owner changes.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

Reader owns note XML documents, per-kind source/template indexes, used IDs and deferred note bodies. Context.part scopes hyperlinks/bookmarks correctly. Writer owns canonical-note-to-package IDs, private anchor exclusions and a separate target/rId map per part. No XML handle escapes; all published markers/text are values.


## Default headers and inline pictures (SDK 0.33)

Reader adds one independent default header converter and a DrawingML picture converter. related accepts an optional relationship identity so multiple image edges remain part-scoped. Writer tracks image relationships per source part, writes the header and merges lossless resources into the package.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


Import also caps aggregate decoded RGBA bytes (including repeated uses) at 64 MiB, independently of compressed OPC/PNG sizes. The unpublished Reader accumulates this budget; an over-budget picture rejects before graph publication. The independent header fixture uses a highly compressible large grayscale PNG referenced twice to qualify this bound.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Reader pending frame nodes borrow the current XML part only until read_frames publishes owned stories. math/frame helpers are private semantic converters. Writer delegates page frames and OMML to their separate concrete source files; no public XML API or GUI dependency is introduced.


## Book compatibility increment (Windows profile qualified)

Reader section state resolves inherited footer bindings and deduplicates local part ownership. Writer emits typed sections/footer parts. These private conversion helpers share the existing story/field/image converters and never expose XML nodes publicly.


## Structured-report compatibility (implementation in qualification)

Page-part caches deduplicate section header/footer stories. IndexSource carries only a pending multi-paragraph contents boundary; field_targets resolve PAGEREF names after bookmarks are complete. Control/table-condition helpers borrow private XML nodes only during conversion.

## Equal-width text columns (SDK 0.37 / writer 0.19)

docx_columns privately reads/writes standard equal-width section columns. Unsupported unequal/explicit definitions report coverage issues; published metadata contains values, not XML handles.


## Scientific document increment (SDK 0.38)

The private external_relationship helper shares role-checked, inert URI extraction between hyperlinks and image links. Returned strings own their bytes. No lookup of external target contents is performed.


## Authored font alternatives (scientific profile)

Private Reader::read_font_alternates and Writer::write_font_alternates isolate standard font-table policy from character properties, OS lookup and image resources. They operate only on owned package/state values.


## Margin-relative sidebar increment

Context.theme_colors owns package-derived RGB only while importing. read_drawing_color resolves solid DrawingML theme references and bounded luminance transforms; no live theme or source XML enters canonical objects.


## Large-document increment (SDK 0.40)

Reader caches immutable decoded images by canonical package part and counts unique RGBA resource bytes. Each placement retains its own object/anchor metadata. The cache exists only during this import.

Writer::prepare_positions builds snapshot-local bookmark endpoints, generated ownership-anchor suppression and paragraph object groups once. paragraph uses those groups for source run boundaries, notes, math and pictures, retaining original Word bookmark IDs and part-local relationships while removing global scans per output run.
