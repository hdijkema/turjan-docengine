# Background ownership and publication

Data holds the document, immutable font configuration, fixed options, mutex/condition, pending snapshot,
ready result/error and per-job stop source. Its jthread is declared last, so its
destructor joins before the preceding shared state is destroyed. LayoutSession's
Connection is declared after Data and therefore disconnects first.

request cancels the active token, coalesces pending snapshots, clears current
output/error and wakes the worker under a short mutex. run takes the latest input,
creates a fresh token, releases the mutex and calls layout_document. It publishes
only if token/generation are current and snapshot identity still matches Document's
thread-safe snapshot. Errors become current diagnostics; cancellation is not an
error. The worker never holds the mutex while performing layout.

Data destruction sets shutdown/cancellation and signals the condition before the
jthread joins. No detached worker, queued GUI callback or raw Document borrow
survives the owner. Typelior's installed viewport test exercises rapid edits,
stale hits, error/recovery, undo and shutdown. No 300-page latency claim is made.

## Immutable job configurations

Data stores shared_ptr<const vector<FontBinding>> and a generation under the
publication mutex. Each job captures owning snapshot/configuration and generation
before releasing the lock. Commit requests and set_fonts both cancel/coalesce work
and advance generation. Publication requires uncancelled work, matching generation
and current snapshot, including same-revision resource replacements. set_fonts
validates/allocates before locking, then atomically replaces pending work. The
worker does no OS font discovery or document mutation. Typelior owns OS-resource
generation/output and real Home-selector integration coverage.

## Table sections 1.2/1.3: sizing and cell geometry

Synchronous preflight and font access copy immutable resource ownership under the short mutex, enforcing owner-thread use. They do not queue/publish worker results or write the document.


## Large-document increment (SDK 0.40)

One ParagraphCache lives exclusively on the worker. Source-owner changes retire affected entries, resource-generation changes clear it, and cancellation never publishes stale results. preview is an owner-thread computation; the later structural-preflight increment below adds private frozen measurement reuse. Result diagnostics report actual reuse while complete page flow is retained.

## Immediate typing increment (SDK 0.41)

A completed worker result gets an immutable paragraph-occurrence index. A trusted text commit may synchronously publish a complete exact result when local shaping proves unchanged flow boundaries. The same font/options generation is retained; changed boundaries use existing cancellation/coalescing. No FLTK or display callbacks enter the engine.

## Cached structural preflight (2026-12-13)

preview captures the current immutable fonts and, when ready has an ordinary-flow
trace, its frozen natural measurements under the publication mutex. Outside the
mutex it copies only cache maps/shared line payloads into a private ParagraphCache,
calls admit_detached to rebind exact candidate owners, then runs the existing
complete cached paginator. Live worker retirement rules remain unchanged.
The active worker's mutable cache is never accessed. No candidate becomes ready,
no observer/history/ID frontier changes and a thrown validation/layout error leaves
the session unchanged. Explicit font replacement clears ready before another
preview can capture measurements from that generation. Missing traces or pending
results use the original uncached path.

Decision: reuse the existing bounded immutable measurement store, preserving the
full paginator as authority. A second table layout implementation or removing
preflight would introduce correctness risks without addressing the measured cause.
This is not table-local incremental pagination: graph validation and all placement
still execute, and cache map copies add source-proportional metadata.
