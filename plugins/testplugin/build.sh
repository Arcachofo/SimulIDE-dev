#!/bin/bash
# Builds the testplugin plugin for Linux: plugins/testplugin/build/bin/libtestplugin.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" testplugin linux "$@"
