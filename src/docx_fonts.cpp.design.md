# DOCX authored font alternatives

Reader::read_font_alternates follows the main part's standard fontTable relationship
and reads w:font/w:altName by expanded names. The unpublished DocumentState owns
family-to-alternative strings. Duplicate/empty families reject; embedded font
resources report an unsupported capability. Ordinary font descriptors do not
become OS handles or arbitrary XML in the model.

Writer::write_font_alternates emits a standard font table and its local relationship
only when the retained map is nonempty. export_docx emits the matching content-type
override. Run/style family names are not replaced. No installed font is embedded,
no file path is interpreted, and no network request is performed.

validate_structure bounds UTF-8 names, map size and chain depth/cycles. Typelior's
FontCatalog independently decides which declared name is available and returns
exact immutable face bytes to Turjan. Conditional checkpoint v36 retains this
policy; synthetic independent OPC, native layout, recovery and private reference
checks verify it alongside formulas. General embedded/obfuscated-font support is
outside this module's current profile.
