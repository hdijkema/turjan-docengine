# field_pagination.cpp design

Pure projection from a final LayoutResult to PAGEREF values. Source bookmark start
positions resolve through retained line ranges and section-aware physical page
occurrences. Displayed numbering is independent from source cached text. A missing
bookmark or missing retained target geometry throws, never silently using a stale
saved number. No font resources, canonical text, history or document revision change.

layout_document seeds the first pass with saved reference caches, lays out the
complete immutable document, derives page values here and repeats only when values
change. Eight passes bound cycles; nonconvergence is explicit. Ordinary documents
still use a single pass. Screen/PDF/input all consume the same stabilized result.
Synthetic tests move a referenced heading across a hard break and check its actual
new page value, stable source cache, Undo, recovery and repeated DOCX saves.
