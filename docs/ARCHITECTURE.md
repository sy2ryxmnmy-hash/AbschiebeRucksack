# Architecture

AbschiebeRucksack is layered so the backend (parsing/analysis) has **no
dependency on the UI**. The GUI depends on the libraries, never the reverse.

```
+-------------------------------------------------------------+
|                        AbschiebeRucksack (exe)              |
|                     src/gui  (Dear ImGui)                   |
|   Application · Theme · LogBufferSink · panels              |
+----------------------------+--------------------------------+
                             | depends on
              +--------------v---------------+
              |        mtk::analysis         |
              |  StringScanner · Entropy     |
              +--------------+---------------+
                             | depends on
              +--------------v---------------+
              |          mtk::core           |
              |  Platform · Error/Result     |
              |  Logger · MappedFile         |
              +------------------------------+
```

## Core principles

- **RAII everywhere.** `MappedFile` owns the OS mapping; the `Application` owns
  the window, worker thread, and ImGui context. No raw `new`/`delete`.
- **No globals.** All state lives inside one `Application` on the stack in
  `main()`. The `Logger` is injected by reference/`shared_ptr`.
- **Error as value.** Fallible calls return `Result<T>` / `Status`, never throw
  across module boundaries — this backs the "never crash" requirement.
- **Threading.** The heavy scan runs on one worker thread; results are published
  under `m_dataMutex`. The lock-free `m_loading`/`m_progress` atomics drive the
  progress bar. Cancellation is cooperative via `m_cancel`.

## Cross-platform strategy

`Platform.hpp` reduces all compiler predefines to one flag set
(`MTK_PLATFORM_WINDOWS/LINUX/MACOS`, `MTK_PLATFORM_POSIX`). Linux and macOS share
the POSIX `mmap` path; only a few specifics diverge (e.g. `MAP_POPULATE` is
Linux-only and deliberately unused). The GUI requests an OpenGL 3.2 Core context,
which is the modern requirement on macOS.

## Extension points (designed, not yet implemented)

The registry/interface seams are already shaped so these drop in without
refactoring:

| Future module            | Seam |
|--------------------------|------|
| PE / ELF / **Mach-O** detection | a format-detector interface returning a common `ImageInfo`; the format is chosen by magic bytes, so Mach-O (relevant on macOS dumps) is just another detector. |
| Process / Network analysis | profile-specific parsers producing row models the existing sortable-table widget renders. |
| Plugin system (`IPlugin`) | plugins register analysis passes, toolbar buttons, and panels against the `Application`; loaded via `dlopen`/`LoadLibrary`. |
| YARA / Symbols / Timeline | additional analysis passes consuming a `MappedFile` and emitting findings into the report model. |
| Report generator (HTML/JSON/MD) | a `Report` model populated by each pass; serialisers per format. |

## Algorithms of note

- **Shannon entropy** (`Entropy.cpp`): 256-bin stack histogram, then
  `H = -Σ pᵢ·log₂ pᵢ`. O(n), zero heap allocation per window.
- **String extraction** (`StringScanner.cpp`): single forward pass accumulating
  printable runs for ASCII; an interleaved-zero heuristic for UTF-16LE. Chunked
  by the loader (8 MiB blocks) so progress advances on huge dumps.
- **Hex rendering** (`Application.cpp`): `ImGuiListClipper` virtualises the row
  list so a multi-GB dump renders only the visible rows each frame.
