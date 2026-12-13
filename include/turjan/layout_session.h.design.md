# Shared background layout contract

LayoutSession owns a shared Document, immutable font plan/options, a scoped
Document subscription and one joinable worker. Construct/poll/destroy on the
Document owner thread. Only immutable snapshots and FontFace copies cross the
worker boundary. result returns an immutable shared layout only if its snapshot
is the current document snapshot. Null means pending or failed; error distinguishes
failure from pending. Old results retained externally remain valid but stale.

Document commit/undo/redo replaces the single pending slot and cancels obsolete
work. No queue grows with edits, no worker touches FLTK or writes the document.
Views can share a session while keeping independent state. Destroying the final
session disconnects its observer, requests cancellation and joins the worker.
Cancellation is cooperative between analysis/shaping operations, not a hard-time
interrupt of third-party calls. Incremental reuse and performance targets are later.

## Replace resources without replacing the session

set_fonts accepts an owning vector of nonempty/unambiguous bindings on the owner
thread. Validation and immutable configuration allocation precede mutation. Success
cancels old work, increments the resource generation, queues the same snapshot and
clears current output/error. History/views/document revision are untouched. Invalid
input retains usable state. Retained old results stay valid; result() is null until
the current configuration completes. Layout options remain fixed. SDK 0.3.1.

## Table sections 1.2/1.3: sizing and cell geometry

preview measures a private candidate against retained session fonts/options without mutation/publication. font_bindings returns shared immutable resources on the owner thread for intrinsic-width commands.


## Large-document increment (SDK 0.40)

Background layout reuses bounded source-identity paragraph measurements within the fixed font/options generation. Explicit font replacement invalidates them. Current-revision publication, cancellation and owner-thread contracts remain unchanged.

## Structural preflight reuse (2026-12-13)

preview may reuse a private copy of the current font generation's published
ordinary-flow measurements. It always validates and paginates the candidate fully;
its observable contract remains synchronous, owner-thread-only and nonpublishing.
No trace/current result means cold fallback. Call public layout_document directly
when an independent uncached reference is required.
