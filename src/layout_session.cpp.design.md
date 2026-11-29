# Background ownership and publication

Data holds the document, fixed fonts/options, mutex/condition, pending snapshot,
ready result/error and per-job stop source. Its jthread is declared last, so its
destructor joins before the preceding shared state is destroyed. LayoutSession's
Connection is declared after Data and therefore disconnects first.

request cancels the active token, coalesces pending snapshots, clears current
output/error and wakes the worker under a short mutex. run takes the latest input,
creates a fresh token, releases the mutex and calls layout_document. It publishes
only if the token is uncancelled and snapshot identity still matches Document's
thread-safe snapshot. Errors become current diagnostics; cancellation is not an
error. The worker never holds the mutex while performing layout.

Data destruction sets shutdown/cancellation and signals the condition before the
jthread joins. No detached worker, queued GUI callback or raw Document borrow
survives the owner. Typelior's installed viewport test exercises rapid edits,
stale hits, error/recovery, undo and shutdown. No 300-page latency claim is made.
