# Reproducing the experiments

Run these commands from blood_lab on Apple Silicon. This directory is independent of both application targets. The scripts read existing builds, native headers and fixture weights from this checkout. They write experimental files under build, vendor and local Blood caches. The compiler also uses its temporary cache. No models need fetching.

## Prerequisites

- The installed Blood 0.0.19 release, Xcode command-line tools, Python 3.11+, CMake, Homebrew whisper.cpp 1.9.6 and matching GGML headers, libraries and plug-ins. Set B to the compiler executable if its temporary path changed.
- The existing Flutter release, hybrid release and staged runtime libraries. See [stage.sh](stage.sh) for the exact paths. The static transcribe archive set comes from .aurascribe/tools/transcribe-build and its matching header from .reference/transcribe.cpp. These are local build prerequisites.
- The WAV at .aurascribe/benchmarks/memory/fixture.wav and the files named in [measurements.json](measurements.json), relative to the parent. The command-line decoders intentionally accept only the known fixture shape. The lab does not change the originals.
- The official [Blood tag](https://github.com/anomalyco/blood/tree/v0.0.19) was inspected separately. The package lockfiles pin the release commit. The first build may need registry access.

## Build and check

```sh
export B=/private/tmp/aurascribe-blood-sdk/toolchains/v0.0.19/blood
export XDG_CACHE_HOME=/private/tmp/aura-blood-cache
"$B" --version
"$B" guide ffi
# Optional, only for repeating the two negative loader tests on another machine
bash fetch.sh
bash verify.sh
```

The optional fetch script obtains parakeet.cpp and a checksum-pinned macOS runtime wheel. It does not install Python packages or fetch models. The current lab has those sources and binaries already. The headless script compiles, checks and lints, exercises the C archive, standalone block, package ring and endpoint, synthetic speaker vectors, abort path, three real decode paths, and verifies the bundle. It expects the documented objc full-package diagnostic on this compiler and records it separately. Negative tests run when their libraries are staged. Intermediate objects and compiler logs stay ignored.

## Interactive checks

```sh
build/runtime
build/AuraLab.app/Contents/MacOS/AuraLab
# Explicit opt-in. Requests microphone access and counts frames for one second.
build/AuraLab.app/Contents/MacOS/AuraLab mic
```

The first command briefly attaches a Blood-only menu and invokes a local menu item. The second uses a unique pasteboard and temporarily registers a shortcut. It prints AX outcomes separately. Exit zero alone does not establish external AX access. The final command does not write audio. Ad-hoc codesigning can change TCC authorization across builds. Do not grant permissions intended for the production app to another binary automatically.

## Reproduce measurements

```sh
python3 compare.py
# Replace the argument with the report path printed on the first line for a new run
python3 results.py measurements.json
bash run.sh sherpa warm
bash run.sh inference cancel
bash run.sh whisper warm
```

Run while idle, with no active recording or shortcut use. The three-way runner launches release menu applications, reads process metrics and terminates only child processes it started. The standalone warm probes print fixture text to the terminal. The measurement runner captures output for equality checks and records numeric results, file hashes and match flags. The existing transcribe command-line workers require a temporary output file, scoped to each invocation. The separate app-level dictation and live hardware comparison remains a future gate.

The local, ignored build and toolchain caches are research artifacts, not a distributable app. The scripts should be reviewed and adapted before use with another checkout or a different OS.
