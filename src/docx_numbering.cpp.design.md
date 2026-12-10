# DOCX simple numbering

Reader::numbering follows the main part's numbering relationship, validates and
owns its XML, indexes unique num/abstractNum IDs and resolves only used level zero.
Different num instances allocate different engine ListDefinitions even when they
share an abstract source. A level-zero startOverride becomes the independent start.
Level paragraph properties are applied before direct paragraph properties, retaining
Word's 720/360-twip hanging geometry. Cached identities avoid duplicate definitions.

Used decimal or bullet levels require a left label and tab suffix. A Symbol F0B7
round bullet becomes Unicode U+2022 with an informational normalization report;
all other separate label fonts, style links, full level overrides, higher used
levels, unsupported formats/properties and suffixes remain explicit losses.
Unused gallery levels are not applied semantics. Missing/duplicate references or
invalid structural IDs reject rather than silently making a paragraph ordinary.

Writer emits single-level abstract/instance pairs in numbering.xml, a main-part
relationship and a content-type override only when definitions exist. Paragraph
numPr carries level zero and the counter identity; resolved pPr carries indentation.
No labels are emitted as w:t. The existing ZIP/XML limits, cancellation and strict
loss policy apply. Independent Python ZIP/XML tests inspect relationship/definition
structure and compare live labels after reimport; user files stay local/read-only.


## Numeric boundary details

Numeric instance/abstract keys normalize their lexical decimal spelling; duplicate
normalized IDs and duplicate level-zero overrides reject. An omitted w:start means
zero in OOXML, which remains outside this positive-start profile. It is reported,
never silently changed to one. Independent omitted-start control checks this limit.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Read only used levels (0..8), root-instance families and level-specific overrides. Style pStyle links do not flatten labels into text. Resolve marker rPr separately from paragraph appearance; normalize the known Symbol round bullet to Unicode. Export one abstract/instance family with preserved levels and standard ilvl/numId references. Full numbering-style indirection remains explicit.
