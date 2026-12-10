# Canonical mathematical expressions

`MathNode` is a compact semantic tree for ordered sequences, UTF-8 mathematical text, square radicals, default round delimiters and function name/argument pairs. It carries no XML, font handle, widget or renderer cache. `validate_math` checks arity and payload while enforcing 512 nodes, depth 16 and 4096 total text bytes.

`Edit::insert_math` inserts one managed U+FFFC atom, creates its exclusive after-affinity bookmark and retains an immutable expression. `set_math` validates and replaces the whole expression without changing its source identity. Ordinary text deletion removes the atom and owned attachment atomically. History snapshots share const expressions; caller-owned mutable data is copied/moved into independent ownership.

DOCX converts the admitted subset to/from OMML. Layout shapes generated mathematical glyphs but retains only two caret stops for the source atom. There is no general formula editor or full TeX layout engine in this initial subset. Fractions, matrices, arbitrary root degrees, math scripts and unfamiliar OMML properties require explicit future support.
