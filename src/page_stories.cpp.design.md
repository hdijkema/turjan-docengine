# page_stories.cpp design

Composes secondary stories after body pagination. Final page occurrences determine
first/default/even footer selection and decimal page restarts. Footer source text
is not rewritten with a transient page number. Paragraph fonts, spans, breaks and
field slots use detail::paragraph_lines, the same primitive as body/table flow.

Header measurement retains the existing reservation contract. Footer line height
is measured before positioning its bottom at page height minus footer distance.
Body floats use the captured anchor page/top; header frames use physical page
coordinates. Text frames retain insets, bounds, fill/outline and owned editable
paragraphs; images retain immutable RGBA and a center rotation. Page-local output
is shared by screen/PDF and native hit/selection consumers.

No new source IDs, persistence, file access or GUI widgets exist here. Narrow side
wrapping, split text-frame flow and mixed physical page setups remain separate
profiles. Tests must distinguish source preservation from exact Word typography.

Facing-page margins translate retained body-relative ink, clips, carets, cells and
rectangles on even physical pages. Absolute page-relative frames remain fixed.
Displayed section numbering remains separate from the validated physical index.


## Structured-report compatibility (implementation in qualification)

Final header selection follows the section that began each physical page, including first/even variants. Continuous changes do not replace the current page header. Output carries the final displayed number; frames repeat only with their selected owning header.


## Margin-relative sidebar increment

frame_origin centralizes the distinction between page, margin and paragraph origins. Margin frames render on their derived anchor page at its physical margin origin and keep the ordinary owned-story shaping, clipping, color and hit geometry. No duplicated or flattened frame text is added to the body.


## Large-document increment (SDK 0.40)

Mirrored-page translation moves paragraph background bands with other source geometry. Derived origins remain shared by paint, input and PDF.
