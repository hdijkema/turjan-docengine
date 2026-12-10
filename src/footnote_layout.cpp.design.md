# Footer reservation and continuation

The constructor indexes owned note text and computes suffix heights/paragraph ends
once. add resolves footnote references intersecting source line intervals, excludes
already-seen IDs (including repeated headers), and trials a page queue. Short notes
reserve their full text when it fits with the body unit on a fresh page. Long notes
lock available footer space; subsequent body units cannot shrink that allocation.
Early keep/header reservations also remain locked when their first unit is emitted.

minimum prefers feasible keep-lines/keep-with-next groups, then widow pairs. When
starting all new notes after earlier queued text is impossible even on a fresh page,
later starts relax instead of rejecting an indivisible reference line. Otherwise a
failed current-page fit lets main flow move the unit to a fresh page. Note order
never changes. Trials mutate only their value argument; accept alone changes seen
IDs and the active queue. Shared paragraph glyphs/source are never rewritten.

finish consumes whole source lines in order, preserves feasible groups and avoids
a one-line tail when space permits. It places used text at the physical page bottom
or below main text, paints one default 240-twip separator gap and retains original
story/paragraph IDs and carets. Continuations must make progress or throw. CPU
cancellation is checked during admission and line consumption. No file I/O, native
widget, new dependency or public aggregate is introduced. See ADR 107 for bounded
table behavior and the installed footnote regression for qualification.


## Header-aware body budget

The job receives the final measured body_top after default-header layout. Footer trials and continuations therefore reserve only the actual remaining body, rather than assuming the authored top margin is still available. No header source enters footnote numbering or queues.


## Final memo integration

begin_page recomputes physical body height for the next header variant after the preceding footer is finalized; continuation cursors retain their authored reading order. Constructor/resource/feasibility checks and final bottom placement remain unchanged.
