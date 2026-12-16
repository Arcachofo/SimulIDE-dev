#!/bin/bash
# Builds the mcs65 plugin for Linux: plugins/mcs65/build/bin/libmcs65.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" mcs65 linux "$@"
