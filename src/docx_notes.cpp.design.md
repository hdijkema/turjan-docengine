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
