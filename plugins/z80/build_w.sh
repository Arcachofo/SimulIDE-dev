#!/bin/bash
# Builds the z80 plugin for Windows (MXE shared Qt): plugins/z80/build_w/bin/z80.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" z80 win "$@"
