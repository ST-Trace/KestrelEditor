# thirdparty

Vendored third-party source code and dependencies.

## Conventions

- One directory per dependency, named after the upstream project (e.g. `fmt/`, `stb/`).
- Record the upstream URL, the exact commit/tag, and the license in a `README.md`
  or `VERSION` file inside that directory. Never vendor a dependency without a
  known license.
- Wire the dependency up in `thirdparty/CMakeLists.txt` only. Other targets link
  against the resulting targets, never against raw paths here.
- Prefer an interface/library target with `SYSTEM` include directories so that
  upstream warnings do not pollute our `/W4` build.
- Disable upstream tests, examples, docs and install rules where possible.
- Never edit vendored sources in place; keep patches as separate `.patch` files
  documented next to them.
