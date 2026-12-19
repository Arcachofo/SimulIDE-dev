#!/bin/bash
# Builds the pic plugin for Windows (MXE shared Qt): plugins/pic/build_w/bin/pic.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" pic win "$@"
