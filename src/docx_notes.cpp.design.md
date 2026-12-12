# Bounded DOCX note policy mapping

Reader::note_properties resolves document settings followed by current single-
section overrides. Exact Word namespaces and namespaced values are used. Duplicate
groups/properties/expanded value attributes and malformed numbers reject. Supported
format/start/restart/position values map to canonical NoteSettings; unmodeled values
and attributes report explicit loss. Footnote sectEnd is normalized to beneathText
with information per Word's documented behavior. Zero starts and endnote eachPage
remain unsupported in this interchange profile. Unused separator-template ID lists
retain the prior unused-template policy; actual note parts/body/separators are not
admitted by this settings mapper.

Writer::note_properties emits effective nondefault document settings in schema
order before compatibility settings. One-section overrides normalize to effective
global values. Ordinary/default settings emit no extra nodes, retaining existing
package bytes and Word reference hashes. Word's omitted endnote format is lowerRoman,
which differs from ECMA's decimal default. Other settings/used note content retain
existing strict loss gates. There is no file/network ownership here: pugixml nodes
and Context/Package belong to the existing converter.

## Used note parts (SDK 0.32)

read_notes resolves internal relationships/content types, retains XML privately and
indexes normal IDs separately for footnotes/endnotes. Standard rule templates map
to the existing automatic separators; custom text/formatting reports note-separator.
Selected template IDs must resolve when a kind is used. note_reference creates one
exclusive source atom/bookmark/object/story graph and defers body reading until the
parent paragraph exists. read_note_bodies reuses story/paragraph/run/style parsing
with the note's own part context. Missing targets, duplicate references/IDs/markers,
nested references and wrong marker placement reject. Unreferenced bodies and absent
markers are explicit unsupported losses, never silently preserved.

prepare_notes assigns package-local IDs in canonical reference order. write_notes
exports original note paragraphs, standard initial/continuation templates and each
part's own external hyperlink relationships. Marker appearance is an optional
canonical NoteMarker, not an editable number or change to paragraph defaults.
The optional single NBSP in the marker run is an owned gap; other whitespace stays
source text. A derived native default materializes its resolved style on import.
Custom marks, note tables and custom separators remain explicit profile limits.
Independent Python OPC/XML, model/recovery and layout/native probes live in Typelior.


## Note interchange qualification (2026-12-10)

Used kinds emit document-wide separator selector IDs -1/0 even with otherwise default policy. The independent settings/part consistency check first exposed the missing selectors and now guards them. Note-free settings retain former bytes.


## Default headers and inline pictures (SDK 0.33)

Notes retain separate semantic IDs; managed images no longer trigger the unrelated anchored-objects loss gate. Images nested in note paragraphs reuse their part-local resource relationships.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Page-relative header text frames and managed math objects are admitted as separate supported object roles; they never enter note numbering or note-part ownership. Legacy/unmapped attachments remain explicit unsupported features.


## Book compatibility increment (Windows profile qualified)

The note exporter loss gate admits mapped paragraph-relative pictures and standalone text frames, while legacy note attachments remain explicit unsupported content. Note IDs/counters are unchanged.


## Scientific document increment (SDK 0.38)

prepare_notes recognizes owned linked images and paragraph-relative square pictures as independent image resources. They pass their own DrawingML/resource serializer, not a note story or lossy generic anchored-object path.
