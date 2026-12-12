# docx_sections.cpp design

Owns DOCX section-boundary and footer-part conversion. Reader::section copies the
preceding effective footer bindings, applies explicit default/first/even references,
resolves each validated local part once and reads ordinary owned paragraphs. The
terminating body paragraph owns section_end; final_section owns the document tail.
An explicit empty footer differs from an absent/inherited binding. Format values
are independent of source XML lifetime. Page dimensions/margins, first-page policy,
start kind, decimal restart and footer distance are typed values.

Writer::section emits ordinary sectPr and stable part-local footer references.
write_page_parts uses the same paragraph/field/image converters as body/header stories.
The host owns all paths and atomic storage; this module has no FLTK or file I/O.
Bad/missing external relationships, wrong content type/root and duplicate variants
reject before model publication. XML is never retained as a private source blob.

Synthetic book OPC and model/layout/recovery tests qualify independent parts,
three next-page sections, empty/numbered footers and strict repeated saves. Mixed physical
page setups, general section-local header variants and broad note-policy changes
remain outside the initial layout profile. See Typelior QUALITY for final evidence.

Header part import and the shared header/footer part writer also live here.
Hyperlinks and images use part-local relationships; XML section references precede
formatting children, and paragraph sectPr follows its other paragraph properties.
Continuous/odd/even starts and section-local header/note variations remain explicit
unsupported layout profiles.


## Structured-report compatibility (implementation in qualification)

page_part is shared by legacy/default and section-local header/footer conversion, with one validated local story per part. Resolved section bindings inherit independently. Export writes deduplicated standard parts and explicit per-section references. Section header stories are not collapsed into the document-wide legacy header.

## Equal-width text columns (SDK 0.37 / writer 0.19)

Each SectionProperties page retains column count/gap/separator through the shared converter. The bounded layout profile independently rejects column changes across sections rather than flattening them.

## Word reference correction

An explicit continuous tail in a multicolumn document now retains final_section even without headers/footers. This keeps balancing intent through ordinary DOCX saves and existing recovery without introducing another page/column model.


## Scientific document increment (SDK 0.38)

Inactive section form protection (formProt=false) is normalized with an informational notice. Active protection remains an explicit unsupported condition; no protected editing contract is implied.
