# Explicit static SDK contract qualified by Typelior's output proof (ADR-026).
find_package(freetype 2.15 CONFIG REQUIRED)
find_path(TurjanCairo_INCLUDE_DIR cairo.h HINTS "${CAIRO_ROOT}/include/cairo")
foreach(name cairo pixman-1 z)
    string(MAKE_C_IDENTIFIER "${name}" variable)
    find_file(TurjanCairo_${variable}_LIBRARY NAMES "lib${name}.a" "${name}.lib"
        HINTS "${CAIRO_ROOT}/lib")
endforeach()
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(TurjanCairo REQUIRED_VARS TurjanCairo_INCLUDE_DIR
    TurjanCairo_cairo_LIBRARY TurjanCairo_pixman_1_LIBRARY TurjanCairo_z_LIBRARY)
if(TurjanCairo_FOUND AND NOT TARGET TurjanCairo::TurjanCairo)
    add_library(TurjanCairo::TurjanCairo STATIC IMPORTED)
    set_target_properties(TurjanCairo::TurjanCairo PROPERTIES
        IMPORTED_LOCATION "${TurjanCairo_cairo_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${TurjanCairo_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "Freetype::Freetype;${TurjanCairo_pixman_1_LIBRARY};${TurjanCairo_z_LIBRARY}")
    if(WIN32)
        set_property(TARGET TurjanCairo::TurjanCairo APPEND PROPERTY
            INTERFACE_COMPILE_DEFINITIONS CAIRO_WIN32_STATIC_BUILD)
        set_property(TARGET TurjanCairo::TurjanCairo APPEND PROPERTY
            INTERFACE_LINK_LIBRARIES gdi32 msimg32 ole32)
    endif()
endif()
