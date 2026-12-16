#!/bin/bash
# Builds the avr plugin for Linux: plugins/avr/build/bin/libavr.so
# Wrapper around plugins/build_plugin.sh (pass --clean for a fresh build).
exec "$(dirname "$0")/../build_plugin.sh" avr linux "$@"
