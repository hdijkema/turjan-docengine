# Ordinary-flow restart checkpoints

Private paginator state for the one-column body/table profile. FlowPoint retains
the physical page, y and emitted line/cell/row counts at each body-block boundary.
LayoutFlow shares unchanged paragraph spacing and retains the source owning inline
picture pointers. It contains no FLTK objects, user preferences or authored data.

Only a controlled inline commit can reuse the trace: topology, styles, page setup,
font/options generation and object atoms are unchanged. Reflow starts before any
preceding keep chain and reuses a suffix only at an identical outgoing page/y.
Changed pages use the same clipping/styling code as full pagination. Unsupported
global dependencies or exhausted work bounds return to the general worker.


Synchronous work has deterministic limits: at most 96 body blocks, 128 natural
paragraph measurements and 16 KiB of newly measured UTF-8. These are work bounds,
not a universal wall-clock guarantee. OS scheduling cannot arbitrarily change the
functional reuse decision; oversized cases keep the general cancelled/coalesced
worker path. The current flow trace resolves body page membership after reflow;
old cell-location indexes decline local reuse after a changed trace.


## Frozen natural measurements (SDK 0.41)

An ordinary worker publication freezes private cache lookup maps while sharing
immutable copy-on-write natural line payloads. The owner thread may read those
maps during bounded paginator restart; it never reads the mutable worker cache or
changes its counters. Exact source owner/text/style/context and font-generation
rules still apply. Changed/object-dependent paragraphs shape normally. The model
retains no cache. The existing worker payload budget remains 128 MiB; concurrently
retained old/new generations can coexist, and maps add source-proportional metadata.
No natural glyph arrays are duplicated merely by freezing a generation.
