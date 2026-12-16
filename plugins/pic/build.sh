#!/bin/bash
# Builds the pic plugin for Linux: plugins/pic/build/bin/libpic.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" pic linux "$@"
