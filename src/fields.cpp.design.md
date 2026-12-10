# fields.cpp: snapshot projection and explicit layout dependency

evaluate_field finds the stable field ID, validates optional layout revision and
physical-page bounds, then resolves bookmark text or decimal page values. Duplicate
bookmark-page entries are rejected rather than choosing an arbitrary occurrence.
A missing target yields missing_target; an existing target without page mapping
yields needs_layout. Input snapshots and externally supplied page data are borrowed
only for the call. No generated string is written back to authored paragraphs.

bookmark_text resolves endpoints by stable paragraph IDs, normalizes extraction
order for reversed ranges, and joins authored spans with LF. It does not recursively
evaluate fields contained in the range, so this first profile cannot introduce a
field-expansion cycle. Rich results, switches, numbering formats and recursion/
dependency diagnostics need explicit later extensions.

Lookups and page-map duplicate checks are simple linear/quadratic loops suitable
for the initial probe; they are not a many-thousand-fields performance claim.
No clock, locale, environment, Word, renderer or platform font lookup is consulted.
All outputs are deterministic for state/context. Typelior owns scenario tests and
the independent installed/headless consumer verifies that the new header/symbols
belong to the core package.

REF now resolves paragraph endpoints through their owning story and block order,
not the allocation registry. Cross-story ranges and intervening table projection
reject explicitly; unrelated cell/box/note paragraphs never leak into plain REF.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Cached fields resolve a custom property when a property key is present; absent keys report missing_target. Static date controls retain their cached selected date. PAGE/NUMPAGES remain pure projections of a revision-qualified physical occurrence; layout supplies each repeating occurrence after pagination.
