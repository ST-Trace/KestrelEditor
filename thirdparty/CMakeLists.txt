# ---------------------------------------------------------------------------
# Third-party dependencies
#
# Every external dependency lives in its own subdirectory here and is pulled in
# from this file. Vendored sources are added with add_subdirectory(); header-only
# or prebuilt packages expose an INTERFACE target that is linked only by the
# targets that need it.
#
# Example:
#
#   option(KESTREL_USE_FMT "Bundle {fmt} for formatting" ON)
#   if(KESTREL_USE_FMT)
#       add_subdirectory(fmt)
#   endif()
#
# Keep this file as the single place where dependency wiring happens; the rest
# of the build should never reference a thirdparty/ path directly.
# ---------------------------------------------------------------------------
