# Private numbering validation

This header declares the core-only cross-module validator. structure.cpp calls it
before admitting list references; the implementation checks kind/start/pattern and
unique nonzero list IDs. Global ID collisions remain structure validation's job.
Callers supply a private or immutable complete DocumentState. No allocations or
references escape beyond the normal validation call, and no document is modified.
