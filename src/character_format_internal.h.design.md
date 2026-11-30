# Private character-span maps for text primitives

Declares pure COW mapping helpers shared by document.cpp and character_format.cpp.
The header is private to the core source target, not an installed public API.
Inputs are valid immutable paragraphs; outputs own sparse canonical resolved spans.
compact removes redundant/default values; slice rebases a text interval; insert,
erase and join transform byte coordinates and preserve effective font values.

Document text primitives publish the returned spans and corresponding bytes in the
same transaction. They preserve original snapshots and existing anchor transforms.
No external identity, thread, IO, callback or independent text model is introduced.
The implementation and its contract evidence are in character_format.cpp/design.
