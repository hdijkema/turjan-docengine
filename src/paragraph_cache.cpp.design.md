# Bounded measurement reuse

Entries own immutable paragraph handles and value copies of natural line/glyph/caret geometry. Each job rebuilds a source-owner map; cancelled jobs may leave only independently valid measurements, and the next job retires replaced source. Font replacement clears the entire cache in LayoutSession. A conservative 128 MiB owned-payload budget counts vectors, glyph carets and strings while excluding shared fonts/pixels and registry-map overhead. When full, existing valid entries are retained instead of cycling the entire document through an LRU on every edit. Placement always receives a copy. Source ownership, width/cell options, issue preservation, cancellation and cold-output equivalence require regression controls.

Exact-content reuse also compares complete text, resolved paragraph style, character spans, origin, width and cell options. A hash only locates candidates; every match is confirmed. Returned line and issue paragraph IDs are rebound to the current canonical owner. The cache stores one representative for equivalent paragraphs, avoiding duplicate geometry for repeated headings/cells without merging source or history.


## Frozen natural measurements (SDK 0.41)

An ordinary worker publication freezes private cache lookup maps while sharing
immutable copy-on-write natural line payloads. The owner thread may read those
maps during bounded paginator restart; it never reads the mutable worker cache or
changes its counters. Exact source owner/text/style/context and font-generation
rules still apply. Changed/object-dependent paragraphs shape normally. The model
retains no cache. The existing worker payload budget remains 128 MiB; concurrently
retained old/new generations can coexist, and maps add source-proportional metadata.
No natural glyph arrays are duplicated merely by freezing a generation.

## Detached candidate reuse (2026-12-13)

admit_detached admits freshly allocated paragraph owners whose complete text, resolved
style and character spans exactly match the retained entry. It rebinds that entry
to the new immutable owner only in the private preflight copy; begin on the live
worker still retires every replaced allocation. Changed/deleted inputs retire
normally. Width, origin,
cell options and dynamic note/field/object eligibility are still checked per lookup.
This supports validated checkpoint copies without trusting external pointer identity
or keeping an obsolete graph alive. Hashes never replace exact comparisons.
