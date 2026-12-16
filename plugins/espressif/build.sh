#!/bin/bash
# Builds the espressif plugin for Linux: plugins/espressif/build/bin/libespressif.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" espressif linux "$@"
