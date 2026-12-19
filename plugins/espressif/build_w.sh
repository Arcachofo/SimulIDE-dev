#!/bin/bash
# Builds the espressif plugin for Windows (MXE shared Qt): plugins/espressif/build_w/bin/espressif.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" espressif win "$@"
