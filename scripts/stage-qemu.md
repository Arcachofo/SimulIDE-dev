# stage-qemu.sh — staging the QEMU fork binaries into the plugins

`scripts/stage-qemu.sh` copies the three SimulIDE-fork QEMU executables
(`qemu-system-arm`, `qemu-system-xtensa`, `qemu-system-riscv32`) into the
plugin resource folders, where `rcc` embeds them into the plugin `.so` files
at plugin-build time. At runtime the plugins extract the embedded binary to a
per-user cache (`~/.cache/simulide/stm32`, `~/.cache/simulide/espressif`)
because `QProcess` needs a real file, not a Qt resource. See
`plugins/espressif/src/espressifassets.cpp` and
`plugins/stm32/src/stm32assets.cpp`.

The script is a **manual copy helper only**. It never builds anything:
building `qemu_qt` and rebuilding the plugins are separate manual steps.

## What it does, per binary

For each of the three binaries, independently (sources may be mixed):

1. Searches for a build output (search order below).
2. Verifies the source really is a SimulIDE fork build: it must contain the
   `arena mapped` string from `simuliface.c` (present in both the Linux and
   the Windows code paths). Upstream QEMU binaries are refused,
   because they don't implement the shared-memory arena protocol the plugins
   speak (`QemuDevice::runQemu()` passes the shm key as `argv[1]`).
3. Copies the binary to its destination, strips the copy
   (`strip`; harmless warning if that fails), makes it executable.
4. Prints `staged <name> <- <source path>` and the staged file's SHA256.
5. If the source came from a `qemu_qt` build directory inside a git checkout,
   prints the checkout path and short HEAD commit, plus a warning if that
   worktree has uncommitted changes (staged binary may not match HEAD).

Destinations:

| Binary | Destination |
|---|---|
| `qemu-system-arm` | `plugins/stm32/resources/bin/linux/qemu-system-arm` |
| `qemu-system-xtensa` | `plugins/espressif/resources/bin/linux/qemu-system-xtensa` |
| `qemu-system-riscv32` | `plugins/espressif/resources/bin/linux/qemu-system-riscv32` |

With `--target win` the script stages the Windows executables instead:
`<qemu_qt>/build_w/app-<arch>/release/qemu-system-<arch>.exe` →
`plugins/*/resources/bin/win/qemu-system-<arch>.exe` (embedded via
`qemu_win.qrc` on Windows plugin builds), stripped with the MXE strip.
There is no sim2_pending bootstrap for Windows.

These paths are gitignored (root `.gitignore`): never commit `qemu-system-*`
files from `resources/bin/`. The ESP ROM images and default eFuse under
`plugins/espressif/resources/bin/esp32/` are the exception — they are data
files, committed in-tree, and are **not** staged by this script.

## Source search order

Per binary, first match wins:

1. `$QEMU_QT_BUILD_DIR/app-<arch>/qemu-system-<arch>`
2. `$QEMU_QT_DIR/build/app-<arch>/...`, then `$QEMU_QT_DIR/app-<arch>/...`
3. `../qemu_qt/build/app-<arch>/...` — `qemu_qt` as a sibling checkout of this repo
4. `./qemu_qt/build/app-<arch>/...` — legacy nested checkout inside this repo
5. **Bootstrap:** the sim2_pending binaries
   (`$SIM2_PENDING_PLUGINS/stm32/...` and `$SIM2_PENDING_PLUGINS/xtensa/...`,
   defaulting to `../../sim2_pending/simulide_plugins/plugins` relative to
   this repo's root). Used only when no `qemu_qt` build output exists; the
   script prints a `BOOTSTRAP:` line so this is never silent.

Environment variables: `QEMU_QT_BUILD_DIR`, `QEMU_QT_DIR`, `SIM2_PENDING_PLUGINS`.

## Manual workflow

```bash
# 1. Build qemu_qt yourself (in its own checkout, out-of-source):
mkdir -p qemu_qt/build && cd qemu_qt/build
qmake ../qemu_simulide_qt.pro && make -j$(nproc)
cd ../..

# 2. Stage the resulting binaries into the plugin resources:
./scripts/stage-qemu.sh        # or: QEMU_QT_DIR=/path/to/qemu_qt ./scripts/stage-qemu.sh

# 3. Rebuild the plugins so rcc embeds the staged binaries:
plugins/stm32/build.sh
plugins/espressif/build.sh
```

Notes:

- After rebuilding `qemu_qt`, always re-run this script **and** rebuild the
  plugins — otherwise the `.so` keeps embedding the previously staged binary.
- The script can be run from any directory; it locates the repo root from its
  own path.
- `--target linux` (default) or `--target win`; build dirs searched are
  `build/` or `build_w/` respectively.
- The full release flow (build qemu_qt, stage, build plugins) is automated
  by `scripts/deploy/release.sh`; see `scripts/deploy/README.md`.

## Troubleshooting

- `MISSING: qemu-system-arm ...` — no `qemu_qt` build output and no pending
  bootstrap binary found. Build `qemu_qt`, or point `QEMU_QT_DIR` /
  `SIM2_PENDING_PLUGINS` at the right place.
- `ERROR: ... does not look like a SimulIDE QEMU fork binary` — the source
  found first in the search order is (probably upstream) QEMU without the
  simuliface arena. Point the env vars at your fork build.
- Plugin build fails in `rcc` about missing files — you haven't staged yet;
  run this script before building the plugins.
- Plugin still runs the old QEMU after restaging — rebuild the plugins;
  staging alone doesn't change an already-built `.so`.
