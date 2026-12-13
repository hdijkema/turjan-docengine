# Local paragraph measurement and geometry reuse

paragraph_locations scans a completed result once and builds immutable source-to-
line segment lookup after excluding global dependencies. patch_paragraph resolves
one changed canonical paragraph, derives its body/cell measurement context and
calls the existing shaping/line-breaking primitive. New measurements must retain
the old physical line count, heights and baseline offsets; generated/object atoms,
repeated or rotated occurrences and fit-text cells reject the local path.

Fresh lines receive the proven original vertical positions and clips. Copy-on-
write LayoutPage payloads preserve all unrelated page geometry. Existing profile
metadata is updated when direct character spans appear/disappear. The session
owns the lookup and fixed font/options generation; no UI or document mutation
occurs here. Rejected cases return null and use the established full worker.

The initial implementation deliberately retains full reflow for changed flow
boundaries. Qualification must compare every source/glyph/caret/cell geometry
against uncached layout, including history, resource replacement and real inputs.


## Changed flow boundaries, in qualification

Changed line counts/heights resume the existing paginator through layout_flow.h.
Complete block-boundary checkpoints allow exact suffix convergence across physical
pages while retaining the established table/paragraph paginator. Body page membership comes from current
checkpoints; secondary-story lookups decline the local path after a flow trace
changes, until general worker layout rebuilds their index. No stale page index can
authorize cell editing. The same-flow path continues to replace only the changed
paragraph's fresh source/glyph/caret lines.

## Floating dependency guard
Floating table documents do not expose local paragraph repair locations: body line widths and anchor pages depend on the table rectangle. They use the full paginator with reusable natural measurements. Ordinary documents retain the existing immediate path.
