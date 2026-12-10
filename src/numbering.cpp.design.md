# Single-level list semantics

Paragraph::list references an immutable document-owned ListDefinition: stable global
ID, decimal/bullet kind, positive start and bounded UTF-8 pattern. Decimal needs
one %1; bullets are literal Unicode. validate_numbering checks complete definitions
and references; structure checks the shared identity namespace. add_list allocates
one independent counter in a private Edit. set_paragraph_list performs a COW binding
change without rewriting text, indents, style or other metadata. Equal bindings are
no-ops. Publication/history/recovery use existing Document transaction rules.

list_labels derives owned paragraph/label pairs from authored body/nested-table
reading order. Registry order, line wraps, pagination and repeated headers never
advance counters. Separate secondary root stories have separate counter scopes.
No-list documents return immediately. TableCellAddress extents skip covered slots.
List labels do not become canonical text or caret positions.

The first profile is decimal and Unicode bullets with positive starts. Chapter
levels, heading/style links, legal/roman/alphabetic formats and arbitrary label
font properties are deliberately absent. Existing HarfBuzz/renderer and bounded
DOCX code are reused; the engine adds no GUI or persistence dependency. Synthetic
host model, installed layout and independent package tests qualify the boundaries.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Validate shared level-zero family roots, unique levels, inherited style references and bounded ancestor placeholders. Source-order per-family counters reset deeper levels when ancestors advance. Repeated pages/headers never advance body counters; secondary root stories have independent scopes. Explicit marker appearance is validated as an ordinary CharacterStyle.
