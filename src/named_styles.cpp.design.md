# Named paragraph definitions and usage resolution

This core-only module owns NamedStyle lookup, optional-property base-chain
resolution, validation and Edit commands. It never loads fonts or uses GUI/storage.
NamedStyle ID/key are stable; name is editable. Definition font/layout fields are
optional, with absent values inheriting from based_on or ordinary defaults.

resolve_named_style returns an owned ParagraphStyle, named origins and definition
name. A local chain rejects cycles/depth above 64. definitions validates unique
nonempty single-line UTF-8 names/keys, IDs and next references before edits publish.
validate_named_styles also compares each linked paragraph's resolved cache with
inherited results. structure.cpp shares the identity check across all object types.

add_named_style allocates from the existing global frontier and generates custom
keys when absent. update_named_style retains immutable key and recomputes all
linked usages/descendants. Non-direct groups update; direct text spans retain
full resolved values. COW clones only changed paragraph caches. Explicit page-break
overrides remain independent of inherited page breaks. Applying a style resets
text overrides unless reset_characters=false (Enter's surviving text). Removal
rejects base/next references from other definitions, then detaches usages while
preserving resolved appearance and clearing link-only page-break metadata.

All commands use the enclosing owner-thread Edit draft/history; invalid state
publishes nothing. Borrowed definition references expire on draft mutation or
snapshot destruction. Snapshots/caches are immutable for layout workers. No style
list order or name is used as paragraph identity. Feature qualification lives in
Typelior model/styles.cpp, native manager smoke, layout/PDF and recovery tests.

Direct paragraph overrides remain group-scoped and text spans remain fully resolved;
this is not complete per-property Word precedence, named character styles or a list
model. Complexity/base-depth/performance are bounded for current synthetic tests,
not a long-document latency qualification.

## Paragraph/architecture increment (2026-12-02)

Paragraph overlay now copies an optional atomic LineSpacing. Absent definitions inherit; explicit multiple/240 remains an override. Existing direct paragraph provenance remains group-scoped.

## Paragraph pagination (2026-12-03)

overlay resolves optional pagination flags independently, including explicit false. Existing whole-layout direct formatting and inherited named-style propagation remain authoritative; snapshot/history machinery requires no parallel model.

## DOCX heading outlines (SDK 0.21)

ParagraphLayout stores outline_level 0..8 (heading levels 1..9) or 9 (body).
ParagraphLayoutPatch keeps absence distinct from explicit 9: a derived style can
inherit a heading or deliberately become body text. Equality, validation and
named-style overlay include the property. It is semantic metadata, not a font or
page-break instruction. No outline navigator or generated TOC is implied.
DOCX w:outlineLvl and conditional host checkpoint v22 preserve this value.
This public value-layout change requires rebuilding all static consumers; writer
0.2 requires engine 0.21. Synthetic DOCX and host recovery/history tests cover it.

## Contextual inheritance (2026-12-09)

The layout overlay applies a present contextual_spacing even when false. Resolved named-style caches, ordinary style updates and Undo use the existing complete layout group. Distinct derived style IDs do not become equal paragraph styles merely because they share a base.


## Default headers and inline pictures (SDK 0.33)

Named-style overlay includes optional aligned_tabs; absence inherits and explicit empty values clear. Existing resolved/default and direct style semantics remain unchanged.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

named_style_list follows the validated based-on chain with absent/inherit versus explicit zero/clear. Applying a named style adopts that list binding. Updating definitions recomputes inherited list usages while preserving differing paragraph list choices, in the same private draft/history entry as visual style changes.


## Scientific document increment (SDK 0.38)

resolve_named_style cascades optional suppress_auto_hyphens alongside other paragraph layout policy. An absent value inherits; explicit false cancels inherited true.


## Large-document increment (SDK 0.40)

Automatic before/after flags and solid paragraph fill cascade through the same optional-property mechanism; explicit false and automatic/no-fill cancel the base.


## Shared registry storage (SDK 0.41)

General structural/style commands explicitly detach the owning standard vector before erase_if. Untouched registries remain shared across immutable snapshots; existing atomic graph validation and history semantics are unchanged.
