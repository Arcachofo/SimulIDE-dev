#!/bin/bash
# Builds the i51 plugin for Windows (MXE shared Qt): plugins/i51/build_w/bin/i51.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" i51 win "$@"
