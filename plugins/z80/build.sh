#!/bin/bash
# Builds the z80 plugin for Linux: plugins/z80/build/bin/libz80.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" z80 linux "$@"
