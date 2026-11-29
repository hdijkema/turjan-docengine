# Engine maintenance

Turjan++ is a standalone C++20 document engine. Do not add FLTK, application menus,
native clipboard/IME or host database dependencies to engine targets. The UI adapter
is fltk-writer; Typelior owns application workflows, persistence and integration tests.

Keep canonical UTF-8 text, stable identities, immutable snapshots and atomic history
as the single authority. Thread boundaries, ownership, validation and failure behavior
belong in public English API comments and adjacent `<filename>.design.md` documents.
Update API/module/build documentation and architecture decisions with behavior changes.

Normal configuration must not download dependencies. Keep optional shaping/layout/
renderer dependencies separate from core package discovery. Verify installed consumers
as well as source builds. Tests use synthetic memory/data and explicit isolated paths;
never read patient data, keys, the user's recovery store or native system clipboard.
Windows is currently qualified; do not claim other platforms or performance targets
without evidence. New source grants remain LGPL-3.0-or-later with upstream notices.
