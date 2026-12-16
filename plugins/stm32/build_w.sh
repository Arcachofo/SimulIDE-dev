#!/bin/bash
# Builds the stm32 plugin for Windows (MXE shared Qt): plugins/stm32/build_w/bin/stm32.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" stm32 win "$@"
