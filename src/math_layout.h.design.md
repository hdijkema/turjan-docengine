# Mathematical layout boundary

`MathBox` owns shaped `PlacedRun` values, baseline-relative horizontal rules and twip ascent/descent/width. `shape_math` consumes a validated immutable tree, an explicit font binding and effective character style. It borrows no GUI objects and returns no pointers into temporary data. The caller integrates one atomic source cluster into the ordinary paragraph layout.

This first horizontal expression profile reuses HarfBuzz and existing immutable font resources. It is not a general OpenType MATH assembly engine; large stretch delimiters, multiscript structures and advanced mathematical spacing are not qualified.
