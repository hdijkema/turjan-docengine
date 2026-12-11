# field_layout.h design

Private optional standalone_field_lines contract. Inputs borrow the current
immutable paragraph/font/note job; output and issue entries belong to that job.
Returning no value keeps the ordinary paragraph path. Display-only shaping calls
paragraph_lines without a NoteFlow, avoiding recursion back into field projection.
No public ABI for virtual source text is exposed.
