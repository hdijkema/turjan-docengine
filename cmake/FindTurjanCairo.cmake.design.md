# Explicit static rendering SDK discovery

FindTurjanCairo resolves Cairo headers/archive, pixman and zlib archives plus the
independently discoverable FreeType config package. CAIRO_ROOT supplies SDK hints;
there is no download or source mutation. TurjanCairo::TurjanCairo carries private
static link requirements and Windows definitions/system libraries from ADR-026.

The qualified SDK is Cairo 1.18.6, pixman 0.44.2, zlib 1.3.1 and FreeType 2.15.0.
Other SDK feature/link combinations require separate qualification. Only renderer
or paged-view requests import this module; ordinary core/layout consumers do not.
The module is installed beside the writer config for independent consumers.
