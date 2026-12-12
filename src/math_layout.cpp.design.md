# Native horizontal expression shaping

The recursive layout builds boxes from mathematical text and combines them on a common baseline. Latin mathematical variables and phi select Unicode mathematical italic outlines; normal runs and function names remain upright. Operators have derived spacing. Square radicals combine the font's radical glyph, radicand and a retained overbar rule. Delimiters and function arguments preserve semantic grouping.

Font selection reuses the supplied immutable face sequence and checks coverage before accepting glyphs. No system font lookup or new dependency is introduced in the engine. Result runs are generated ink, so source-byte selection/caret geometry belongs to the enclosing one-atom `LineBox`. Rules move with line placement and the shared Cairo screen/PDF painter.

Bounds and limits: canonical validation precedes recursion. This compact initial subset does not implement full MATH-table assemblies or arbitrary large formulas. Synthetic model/layout tests and an independent OMML fixture qualify the admitted horizontal cases; visual Word comparison remains a separate acceptance gate.


## Scientific document increment (SDK 0.38)

Temporary MathFont instances borrow the exact immutable FontFace bytes/index/axes and reuse HarfBuzz OpenType MATH constants and vertical variants. Text boxes measure actual glyph ink. place_box shifts child baselines/rules while preserving one source atom. Fractions use numerator/denominator shifts, axis, gaps and a rule; scripts use font scale/shift; arrays retain ordered rows and empty row spacing; delimiters select real tall glyph variants; indexed roots place a smaller degree. Glyph assembly beyond available variants, full operator spacing/alignment points and arbitrary professional equation layout remain outside this bounded profile.


## Actual Word-reference correction

Empty equation-array rows now reserve the exact mathematical face ascent/descent/leading instead of a guessed fraction of em. Standalone display expressions are centered by paragraph layout within the authored indent region; paragraph formatting and source AST stay unchanged.
