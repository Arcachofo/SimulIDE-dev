#!/bin/bash
# Builds the i51 plugin for Linux: plugins/i51/build/bin/libi51.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" i51 linux "$@"
