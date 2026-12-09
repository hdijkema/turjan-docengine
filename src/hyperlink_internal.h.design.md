# COW hyperlink projection helpers

Private core declarations return owned HyperlinkSpan vectors for scalar-aligned
text primitives. Inputs are borrowed immutable/candidate paragraphs; vectors retain
URI/tooltip values, never paragraph pointers. Slice coordinates become relative
to the new text. Insert expands strictly interior links and shifts edge links;
erase closes the removed interval; split/join use slices and coalesce equal
neighbors. No layout, UI, path resolution or network behavior belongs here.
Allocation/validation failures discard the existing Edit draft.
