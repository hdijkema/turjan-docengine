# Structured OMML interchange

`Reader::math` decodes expanded-name OMML into bounded canonical nodes. Sequences, text (upright/default italic), square radicals with hidden degree, default round delimiters and functions are admitted. Unsupported structural nodes and properties are diagnosed; arbitrary source XML is never retained or executed. The expression owns one managed inline source atom and an exclusive bookmark.

`Writer::math` reconstructs standard OMML from the owned tree. Mathematical runs declare the mathematical font. Radicals remain `m:rad`, groups remain `m:d`, and function names/arguments remain separate. DOCX roundtripping therefore preserves semantics rather than replacing an equation with display Unicode or a bitmap.

The Python `typelior/tests/docx/review.py` package is generated independently of this exporter and inspects two save cycles with ElementTree/zipfile. Canonical and recovery validation independently constrain topology and resource size. General OMML, displayed equation paragraphs, fractions, script structures, explicit run colors and nondefault delimiter properties are outside this first subset.


## Scientific document increment (SDK 0.38)

Reader maps standard OMML f, sSup, sSub, eqArr, indexed rad and oMathPara into typed owned nodes; default control properties never become arbitrary retained XML. Missing/duplicate operands, unsupported layout options and unknown structures reject. Writer reconstructs semantic OMML and preserves display wrapping and empty array rows. The new synthetic science fixture checks three independent generations and malformed inputs.
