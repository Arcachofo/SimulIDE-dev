#!/bin/bash
# Builds the stm32 plugin for Linux: plugins/stm32/build/bin/libstm32.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" stm32 linux "$@"
