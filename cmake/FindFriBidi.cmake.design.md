# Static FriBidi package discovery

The selected upstream Meson build installs headers, a static library and pkgconfig
metadata, without a CMake package. This module finds explicitly provisioned inputs
via FriBidi_ROOT or ordinary CMake search prefixes, reads the installed header's
version and defines FriBidi::FriBidi with the static-link macro. No downloads or
source changes occur. This first profile requires a static SDK; do not point it at
an import library for a DLL. Only the optional paragraph layout component uses it.
