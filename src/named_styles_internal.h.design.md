# Internal named-style validation boundary

Declares detail::validate_named_styles for document.cpp restore and commit paths.
Its definition lives in named_styles.cpp and validates definition references/base
chains plus linked paragraph cache consistency. It borrows immutable draft/state,
allocates temporary indexes and throws before publication on invalid data. No state,
GUI, callbacks or ownership cross this private header. It is not installed SDK API.
