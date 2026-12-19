#!/bin/bash
# Builds the avr plugin for Windows (MXE shared Qt): plugins/avr/build_w/bin/avr.dll
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" avr win "$@"
