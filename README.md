# generateGtables

Precompute **secp256k1** affine multiples \(1G \ldots 2^{20}G\) for crypto workloads that need large fixed-base G-tables.

Two delivery modes share one library core:

| Mode | Binary / API | When to use |
|------|----------------|-------------|
| **A — Offline files** | `generate_gtables` CLI | Ship or cache `gtable_x.bin` / `gtable_y.bin` next to a long-running app |
| **B — Load-time RAM** | `gtable_generate()` | Single executable; generate once at process start (startup wait is fine for long runs) |

Neither mode embeds ~64 MiB of tables into the binary.

## Table format

- **Count:** \(N = 2^{20} = 1{,}048{,}576\) points (configurable downward via API/`--points` for debug)
- **Index \(i\):** coordinates of \((i+1)\,G\) for \(i \in [0, N)\)
- **Storage:** separate raw files or buffers
  - X: \(N \times 32\) bytes (big-endian field elements)
  - Y: \(N \times 32\) bytes
- **No header** (historical layout preserved)
- Full size: **32 MiB per coordinate** (~64 MiB total)

Index 0 is the well-known generator \(G\); `gtable_verify_generator()` checks this.

## Build (CMake + vcpkg)

```powershell
# Once: install dependency
vcpkg install secp256k1:x64-windows

cmake -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

Outputs (Release):

- `build/Release/gtable.lib` — shared core
- `build/Release/generate_gtables.exe` — Mode A CLI
- `build/Release/load_time_init.exe` — Mode B example

## Mode A — write files

```powershell
.\build\Release\generate_gtables.exe --out-dir .
# options: --threads N  --x-only  --y-only  --no-verify  --points N
```

Spot-check bins:

```powershell
python scripts/extract_points.py --x gtable_x.bin --y gtable_y.bin
```

## Mode B — generate at load (library)

```cpp
#include "gtable.h"

gtable table = {};
gtable_options opt = {};
opt.threads = 0;  // hardware concurrency
opt.want_x = 1;
opt.want_y = 1;

if (gtable_generate(&table, &opt) != GTABLE_OK) { /* fail init */ }
if (gtable_verify_generator(&table) != GTABLE_OK) { /* fail init */ }

// Long-running work uses table.x / table.y ...

gtable_free(&table);
```

Link with `gtable` and **libsecp256k1**. Startup may take seconds; that is expected for full tables on a long-lived process.

## Core improvements vs the original tool

- Per-thread `secp256k1` contexts (safe multi-threading)
- Single-pass X+Y (no double full-table generation)
- Incremental \(+G\) walk after seeding each range (much faster than scalar mult every index)
- No mutex on disjoint buffer writes
- Thread count from `hardware_concurrency` (overridable)
- C API for embedding; optional disk save/load

## License / dependency

This project is released under the [MIT License](LICENSE).

It depends on [libsecp256k1](https://github.com/bitcoin-core/secp256k1) (also MIT). Follow that project’s terms when redistributing the library itself.
