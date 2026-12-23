#!/bin/bash
set -eu
cd lease
B=${B:-/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood}
"$B" test
"$B" check
"$B" lint
"$B" build lease --emit staticlib --emit-header ../build/lease.h -o ../build/liblease.a
clang -I../build check.c ../build/liblease.a -o ../build/check-lease
../build/check-lease
