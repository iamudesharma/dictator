#!/bin/bash
set -eu
export DYLD_LIBRARY_PATH="$PWD/$1/vendor"
exec "./build/$@"
