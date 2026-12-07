# Static miniz export annotations

The upstream CMake normally generates this header. Our private static archive uses an empty MINIZ_EXPORT, so no DLL import/export annotation is needed. It has no runtime behavior or public SDK exposure; upstream source remains unchanged. Building and linking the installed DOCX consumer proves the shim is sufficient.
