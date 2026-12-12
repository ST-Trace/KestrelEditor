# Clavix

A terminal editor with Vim-style modal editing, built-in LSP support, multi-language
dynamic scripting and sandboxed WebAssembly (WASM) plugins. Ships as a single static
binary.

## Architecture

The front-end and the editor core are separate layers that exchange only two things:
semantic input events, and immutable view snapshots. The core owns the document; the
front-end owns nothing but pixels.

```
  input events
       |
       v
  Core::Session        editing state, buffer, undo, registers
       |
       |  ViewState (immutable snapshot)
       v
  Ui::Renderer         decides what the screen should look like
       |
       |  draw calls
       v
  Ui::Canvas           cell grid, front/back buffers, damage tracking
       |
       |  Present() -> changed rectangle
       v
  Ui::Backend          terminal, GUI, or a test recorder
```

`Ui::Canvas` is the compatibility seam. It is a plain grid of cells with colours and
attributes, so any backend that can paint cells -- a terminal, a GUI toolkit, or a
recorder used by tests -- can drive the editor without touching the core. The current
FTXUI front-end is an interim backend; the ANSI backend and the removal of FTXUI are
the next step.

## Build

```bash
cmake --preset msvc
cmake --build --preset debug     # -> build/bin/Debug/Clavix.exe
cmake --build --preset release   # -> build/bin/Release/Clavix.exe
```

Requires CMake 3.30+ and Visual Studio 2022 (MSVC 19.44+, C++26 via `/std:c++latest`).

## Run

```bash
Clavix.exe file.txt       # the editor
Clavix.exe --selftest     # engines, config round-trip, canvas invariants, editing
Clavix.exe --canvas-demo  # draw one frame into a canvas and dump it as ANSI
```
