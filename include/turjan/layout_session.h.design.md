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
