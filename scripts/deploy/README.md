# Release automation

One command builds and packages SimulIDE, its plugins and the qemu_qt fork
for Linux (AppImage) and Windows (MXE cross-build, shared Qt):

```bash
scripts/deploy/fetch_tools.sh          # once: linuxdeploy + qt plugin into ~/tools
scripts/deploy/release.sh              # both platforms
scripts/deploy/release.sh --linux      # or one of them
scripts/deploy/release.sh --win --skip-qemu --no-smoke
```

Output goes to `dist/<VERSION>-<RELEASE>/`. VERSION and RELEASE are read from `SimulIDE.pri`.

| File | What |
|---|---|
| `SimulIDE_<ver>-x86_64.AppImage` | Linux, Qt bundled |
| `SimulIDE_<ver>_Win64.zip` | Windows portable folder, Qt/MinGW DLLs bundled |
| `components/linux/<Set>.zip`, `components/windows/<Set>.zip` | plugin component sets for the installer |
| `components/components2.txt`, `components/info/<Set>.txt` | installer catalog and set manifests |
| `manifest.txt` | commits, Qt versions, SHA256 of every artifact |
| `logs/NN-<step>.log` | one log per step |

Uploading to the server is manual: copy `components/` to
`direct_downloads/components/` and publish the AppImage and zip.

## Steps

Each step works on its own; `release.sh` runs them in this order and stops
at the first failure:

1. `build_qemu.sh <linux|win>`: builds qemu_qt. It refuses a dirty worktree unless `--allow-dirty` is given. Windows builds use `MXE_QEMU` (~/mxe-static).
2. `../stage-qemu.sh --target <linux|win>`: copies the QEMU binaries into `plugins/{stm32,espressif}/resources/bin/<os>/`.
3. `build_app.sh <linux|win> [--clean]`: SimulIDE in `build_dist_L64/` or `build_dist_W64/`. The Windows build also writes `lib/libsimulide.a`.
4. `build_plugins.sh <linux|win>`: clean build of every plugin except testplugin. On Windows it must run after step 3.
5. `package_linux.sh` / `package_win.sh`: produce the AppImage or the zip, plus a headless launch test. The Windows launch test runs only if wine is installed.
6. `package_plugins.sh <linux|win>`, then `package_plugins.sh data` (sets without plugin, listed in `data_sets.txt`) and `package_plugins.sh catalog`.

Before step 1, `release.sh` stops if SimulIDE or the components repository have
uncommitted changes (`--allow-dirty` accepts them), or if the catalog template
or a data set is missing. `package_linux.sh` stops if the AppImage has no Qt
sound plugins (package `libqt5multimedia5-plugins`).

## Settings

All settings are in `config.sh`, and each one can be overridden from the environment:
`MXE_SHARED` ($HOME/mxe-shared), `MXE_QEMU`, `QMAKE`, `QEMU_QT_DIR`,
`COMPONENTS_DIR` (catalog template and the last published zips of the sets without
plugin; not in git), `COMPONENTS_REPO` (components repository, with those sets),
`TOOLS_DIR`, `EXAMPLES_DIR` (optional examples/ folder for the packages),
`DIST_DIR`, `JOBS`, `PLUGIN_STAMP`.

MXE keeps the absolute path where it was built (qmake links, Qt .pri/.prl and
pkgconfig files). If an MXE tree is moved or renamed, those must be updated.

The plugin-to-set mapping (avr→AVR, stm32→STM32, …) is in `plugin_sets.txt`.

The plugin version stamp (yymmddHHMM) is created by each `release.sh` run and
saved in `dist/<ver>/plugin_stamp`, so users are offered the new plugins as an
update. A data set gets it only if its content changed since the zip in
`COMPONENTS_DIR`. After publishing, copy the new data set zips and
`components2.txt` there. `package_plugins.sh` run on its own reuses the saved stamp. Set
`PLUGIN_STAMP` to force a value. If you build Linux and Windows in separate
runs, upload `components/` after the last one.

## Plugins and the AppImage

Plugins are installed into the user's config `components2/<Set>/` folder,
which is writable. They are dlopen()ed into the AppImage process: SimulIDE
symbols resolve from the executable (`-Wl,-export-dynamic`) and Qt resolves
from the bundled libraries. Because of this, build the Linux plugins with
the same Qt and compiler as the AppImage. The plugin's Qt must not be newer
than the bundled Qt.

The AppImage needs glibc at least as new as the build host's. That version
is recorded in `manifest.txt`. To support older distros, run the Linux steps
in an older distro container, such as Ubuntu 20.04 or 22.04.
