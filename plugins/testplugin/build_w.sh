#!/bin/bash
# Builds the testplugin plugin for Windows (MXE shared Qt): plugins/testplugin/build_w/bin/testplugin.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" testplugin win "$@"
