# column_layout.cpp design

Private coordination for equal-width paragraph-body columns. balanced_columns
calls the existing paginator at full physical height, then searches a smaller
capacity for only its last physical page, at most sixteen additional trials.
Previously completed pages retain full capacity. Trials use one immutable snapshot
and the same paragraph/keep/widow rules; no alternate source model or text renderer
is introduced. Cancellation/error propagation remains the paginator's contract.
Ordinary single-column documents invoke one pass. This is a bounded initial
balancing policy, not exact Word balancing or an incremental-performance claim.

The caller owns fonts/options and supplies a synchronous pass closure with an
optional page/height bound. Intermediate results remain job-local; only the chosen
result is published. A trial must retain physical page count and have no layout
issues. Existing overflow diagnostics are never hidden by balancing. Derived
separator rules reuse LayoutBorder and the standard raster/PDF stroke path.
shift_column_line translates glyph, caret, cluster, image, rule and clip coordinates
together, preserving canonical source offsets and the ordinary body story.

The first profile admits a paragraph body with one fixed column configuration;
secondary stories, tables, objects, fields and intervening section boundaries are
explicit layout failures. Synthetic and private source tests cover flow, balanced
heights, separator placement, source hits, physical breaks and repeated saves.

Balancing trials preserve keep-lines, keep-with-next boundaries and widow constraints that were feasible in the full-height baseline. Per-paragraph first/last flow areas and fragment line counts are derived from retained source geometry. A trial cannot make an otherwise feasible keep impossible merely by shrinking its artificial capacity.

## Word reference correction

Word-reference correction (SDK 0.37.1): ordinary document-end columns fill at full body height. Only an explicit continuous tail activates the bounded balancing policy. The separator follows occupied flow height and uses a three-quarter-point stroke; this avoids inventing a shorter balanced section or extending the rule into unused bottom capacity.


## Large-document increment (SDK 0.40)

Physical column translation also moves the retained paragraph background band. Fill remains in canonical twips and never depends on viewport scale.
