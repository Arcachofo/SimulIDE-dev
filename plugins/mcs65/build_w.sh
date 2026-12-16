#!/bin/bash
# Builds the mcs65 plugin for Windows (MXE shared Qt): plugins/mcs65/build_w/bin/mcs65.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" mcs65 win "$@"
