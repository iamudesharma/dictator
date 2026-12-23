#!/bin/bash
set -eu
cmake -S build/parakeet -B build/pk -DCMAKE_BUILD_TYPE=Release -DPARAKEET_SHARED=ON -DPARAKEET_BUILD_SERVER=OFF -DPARAKEET_WITH_CED=OFF -DPARAKEET_WITH_VOICEDETECT=OFF -DGGML_METAL=OFF -DGGML_NATIVE=OFF
cmake --build build/pk --target parakeet-cli -j3
