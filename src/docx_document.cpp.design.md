# docx_document.cpp

## Responsibility

Document, paragraph, styles and bookmark conversion. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

import_docx resolves main/styles/theme parts, reads defaults/styles/page/story order, closes bookmarks and validates a private checkpoint through Document construction. export_docx serializes the body/styles/OPC graph without editing source. Reader/Writer recurse stories through table conversion.

## API, ownership and failure behavior

Paragraph-style on/off overrides follow the Word reference capture. Style IDs/keys are fresh and Word may localize them. Resolved direct layout groups are marked direct so restoration and subsequent style edits preserve cache consistency. Empty cell tails required by Word are explicit informational normalization. Character styles have no canonical counterpart: `Reader::character_style` flattens a run's style and its `basedOn` chain (at most 16 levels, a longer or cyclic chain throws) on top of the paragraph's resolved formatting, `Reader::run_format` applies direct properties after it, and the lost link is information. Paragraph marks of empty paragraphs use the same path. `first_id` starts the private identity counter at a host frontier (`Reader::first`/`fixed_root`), so the checkpoint never collides with identities of the live document it will replace.

## Relationships and qualification

Public docx.h; package/property/table helpers; canonical Document validation. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.

## Explicit compatibility profile (SDK 0.20.3)

`Reader::read_settings` follows the actual internal settings relationship and
parses only the namespaced compatibilityMode setting. Missing mode defaults to
12, as specified by Microsoft; duplicates, malformed values/roots and negative
values reject. No settings values are added to authored state. Other settings
remain outside this increment. Reader::table reports non-15 percentage tables
as unsupported; approved partial import applies the modern model semantics.

Export writes word/settings.xml with mode 15, its relationship and content-type
override. Without it Word used legacy mode 12, expanding percentage widths by
cell-margin overhang. Existing pugixml/OPC machinery is reused. No macros, user
Word process, files or network are accessed by the library.

## Outline preservation and fixed margins (0.21)

Paragraph export writes a resolved outline override only when it differs from
the paragraph's named-style/default outline. This prevents default 9 from masking
inherited headings and keeps unrelated legacy exports byte-stable. Style export
retains authored optional values, including explicit body level 9.

Word permits negative top/bottom margins with fixed header/footer behavior. The
current PageSetup/body flow cannot represent that policy. Reader::page reports
fixed-page-margins as DocxUnsupported even with omission approval; it neither
clamps nor invents a positive-margin equivalent. Other malformed page dimensions
retain validation errors. The host can explain the limitation without replacing
the working document.

## Default package byte stability

Writer::styles omits the redundant default body outline from docDefaults as well
as unchanged paragraph overrides. This retains source hashes of existing Word
reference packages. Named-style/direct body overrides still emit explicit 9;
model DOCX tests cover both forms. The retained percentage-width baseline detects
an unintended redundant default and verifies its removal without changing the
reference hashes or tolerances.

## Legacy table contextual switch (2026-12-09)

read_settings explicitly reports an enabled allowSpaceOfSameStyleInTable as contextual-spacing-table-compatibility. The switch reverses the normal cell rule and has no canonical property in this increment, so strict import cannot silently claim to preserve it. False is harmless. Ordinary contextual spacing in cells is implemented by shared layout.


## Default-byte preservation (2026-12-09)

Writer omits a contextual value equal to its inherited/default layout, while preserving false overrides of true. Ordinary docDefaults omit false. Reader root materialization keeps the optional property absent when both package/default are false and it was not authored; true document defaults and explicit false remain represented. This preserves existing source-hashed Word fixture packages without changing baseline hashes.

## Hyperlink import/export (2026-12-09)

Reader records UTF-8 ranges while recursively importing visible link runs and their existing appearance. External relationship IDs and internal anchors resolve to an opaque target, with tooltip retained; adjacent equal fragments coalesce. Nested links and unsupported navigation frame/location semantics report explicit loss; missing/malformed relationship data rejects. Writer splits at link/character/bookmark boundaries, wraps runs, generates external relationships and internal w:anchor, and emits xmlns:r only when needed. Packages without links keep their old bytes.


## Single-level lists (2026-12-09)

Direct numPr binds semantic counters and applies level paragraph geometry before direct formatting. Used style/default numbering reports the deferred hierarchy profile. Export inserts semantic numPr in pPr and optionally emits numbering relationships/content types. No-list package bytes remain unchanged.


## Explicit ligature policy (2026-12-09)

Materializing imported root character defaults must not manufacture an authored font_default ligature override. It remains absent when unspecified, retaining old recovery/package profiles. Explicit nondefault Word policies survive named/flattened/direct formatting.

Empty paragraphs also check a legacy font_default reset over an explicitly
configured named base. Such a reset has no OOXML value and reports a loss rather
than disappearing through the empty-run path. The model regression covers this.

## Note policy/appearance increment (2026-12-09)

Settings parsing invokes Reader::note_properties before generic known-child
validation; the one section invokes it again for effective overrides. Export calls
Writer::note_properties before compatibility settings. Detailed mapping belongs
to docx_notes.cpp; actual note references/parts remain gated.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

Import indexes note parts before body reading, creates managed atoms at exact source positions, then converts deferred note stories. Leading own-marker runs retain resolved appearance separately; their optional single NBSP suffix is an owned gap. Other text stays editable. Bookmarks use part-local source IDs; generated ownership names avoid source-name collisions. Export splits at both note atom sides, emits actual note references/body markers and excludes internal ownership bookmarks. Each part owns hyperlink relationships; note content types/relations are emitted only when used. Actual paragraph markers stay in original stories. Standard separators are generated in note parts; unsupported templates/legacy attachments remain strict errors.


## Default headers and inline pictures (SDK 0.33)

Section/header conversion and paragraph drawing atoms reuse existing story/run/style paths. Export emits a real default-header reference/distance and namespace-scoped picture markup; ownership bookmarks remain internal. Package generation includes header content type and image relationships/media.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Paragraph conversion selects a supported modern AlternateContent exactly once. Complex/simple fields and static date controls become atomic typed fields; custom string document properties remain separate owned metadata. Style numPr resolves through the ordinary list model. Structured mathematics delegates to docx_math; page frames are deferred until their anchor paragraph owns a stable source location. Writer emits first/default header edges, titlePg, standard fields/date controls, custom properties and reconstructs owned OMML. Scoped relationships remain package-only; no external resource fetching is introduced.


## Additional compatibility boundaries

A paragraph whose explicit list value is zero emits numId=0 when its named style would otherwise supply numbering. This preserves manual cancellation across save/open while keeping its named style and indents.


## Book compatibility increment (Windows profile qualified)

Preserves inline hard page breaks as FF, paragraph section boundaries and final-section bindings. Footer page-number gallery wrappers normalize informationally into normal source paragraphs/fields. DrawingML frame and image namespaces are emitted independently; source byte boundaries stay authoritative.


## Structured-report compatibility (implementation in qualification)

Detect sectioned input before the legacy header path. Stream an outer TOC across ordinary paragraphs, retain nested scalar PAGEREF atoms, resolve targets after bookmarks, and accept a block-level bookmark end only after a real paragraph. Scalar text/date/dropdown controls become owned local cached fields. Export keeps standard complex-field boundaries and does not duplicate internal index bookmarks.

## Equal-width text columns (SDK 0.37 / writer 0.19)

Global page conversion preserves equal-width text columns through docx_columns. The ordinary tail-section writer emits standard cols metadata; source paragraph ordering and soft/hard breaks remain canonical.


## Scientific document increment (SDK 0.38)

Paragraph content admits ordinary oMath and display oMathPara as one owned source atom. Standard saves retain structured formulas and linked-picture anchors; generated ownership bookmarks are not exported as user bookmarks. Disabled form protection is normalized while active forms reject. Paragraph hyphenation policy is preserved across direct and inherited layouts.


## Actual Word-reference correction

Word-PDF reference correction: character-style on/off properties toggle the paragraph base through the basedOn chain. Direct run properties apply afterwards as absolute values. Paragraph-style inheritance keeps its separately qualified absolute policy. This fixes a strong character style canceling inherited bold without changing stored paragraph styles.


## Margin-relative sidebar increment

read_styles also captures a package theme color scheme with explicit RGB/system lastClr values. read_settings retains autoHyphenation, issuing an informational runtime-coverage notice; export writes the authored setting. No automatic hyphenation or external dictionary download is introduced.


## Large-document increment (SDK 0.40)

Export distinguishes inherited automatic-spacing/fill values from direct overrides. False can cancel a named style without detaching it. Standard XML retains all values; appearance does not use a private document-name branch.

Writer::prepare_positions builds snapshot-local bookmark endpoints, generated ownership-anchor suppression and paragraph object groups once. paragraph uses those groups for source run boundaries, notes, math and pictures, retaining original Word bookmark IDs and part-local relationships while removing global scans per output run.

## Word-confirmed OPC/default text correction (SDK 0.42.1)
Main-part content type resolves its exact Override before case-insensitive
extension Default; duplicate matching declarations or an invalid explicit
override reject. Macro-enabled content remains a reported open DOCM gap.
run_text interprets inherited xml:space before appending canonical UTF-8 bytes:
preserve remains exact; default trims surrounding ASCII space and maps literal
TAB/CR/LF to spaces, retaining repeated interior spaces. Explicit tab/break nodes
remain structural. Significant NBSP note suffix handling is unchanged. The
namespace resolver recognizes reserved xml without requiring xmlns:xml.
The public pinned whitespace input was accepted/resaved by Word, and Typelior's
strict two-cycle output now matches its logical main-story text digest. Model
roundtrip alone was insufficient to find this bug. No full Word parity is claimed.
