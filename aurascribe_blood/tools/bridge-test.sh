#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
swiftc -module-cache-path /private/tmp/aura-blood-module-cache -import-objc-header build/Core.h tools/bridge.swift build/libAura.a -o build/bridge-test
build/bridge-test
