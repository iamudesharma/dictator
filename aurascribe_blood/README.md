# AuraScribe Blood for Apple Silicon

This separate macOS app uses Blood 0.0.19 and Apple frameworks. Its bundle ID is `com.aurascribe.blood.experimental`. Flutter and Dart are absent from the running app. This remains a hybrid port with Swift platform adapters and native inference helpers.

## Try dictation

Quit the Flutter menu app before testing global shortcuts. From this directory run

```sh
open 'build/AuraScribe Blood.app' --args --settings
```

Open **Test dictation** from the sidebar or the microphone **B** menu. **Try sample** transcribes the existing project WAV into a private editor. **Record** requests microphone access on first use. Click it again after granting access, then press **Stop** to finish. Practice bypasses the system clipboard, external insertion and history.

For external dictation, grant **AuraScribe Blood** Accessibility under **General**. Relaunch if prompted. Focus a text field, hold Option, speak after the indicator appears and release. If focus changes, check the target before using **Paste last dictation**. Recovery text expires after five minutes. Ad-hoc signing can require permission renewal after rebuilding. Do not test in sensitive fields.

**General** lets you select a held modifier or Control taps. **Global shortcuts** combines Control, Option, Command and optional Shift with letters, digits, punctuation, navigation, keypad or function keys. Save registers all five actions together. A conflict preserves the previous bindings.

**Speech models** lists installed engines, imports, and verified catalog downloads. The default is Parakeet v3. For Moonshine, compare **Per clip** with **1 minute** or **5 minutes**. **Keep warm** sets a 24-hour ceiling. Memory pressure can release an idle worker. Preload applies to retained Moonshine on launch. Streaming uses a separate worker for each session.

**Output** enables live typing. Nemotron streams audio. Whisper, Gemma and GGUF models use periodic snapshots of the active WAV, with at most one preview decode in flight. This can increase CPU and memory use. A matching output profile switches the session to final delivery so its steps can see the complete text. Moonshine produces speculative previews for up to 30 seconds and finishes on stop. Stable words are appended once. English number formatting holds incomplete numeric phrases back. A revised prefix stops automatic insertion and leaves the full final transcript available for recovery. Cancel cannot undo text already inserted. Grammar, vocabulary and custom profiles apply in final mode. Raw dictation bypasses transformations.

**Vocabulary** accepts one replacement per line. **Output** applies up to 20 steps per scope. Prefix a bundle ID with ! to skip the global profile. Test the pipeline in **Playground**. **Labs** supports personal commands, plain text export and import. Selection commands work best from the menu or a shortcut with text selected in the target app.

```text
# Vocabulary examples (omit this heading)
aura scribe => AuraScribe
com.apple.TextEdit|per cent => percent

# Output examples
* | cleanup
com.apple.TextEdit | uppercase
!com.apple.Mail | translate Hindi

# Labs example
Shorten => Make the selection concise without changing facts.
```

## Code boundaries

| Area | Implementation |
|---|---|
| Windows and controls | Blood calls AppKit selectors directly in `core/appkit.blood`. Screens, menu, editor, dialogs, device pickers, shortcuts, credential entry and annotation controls are in `screens`, `tray`, `dialog` and `accessories`. Run `python3 tools/bind.py` after changing the selector allowlist. |
| Dictation | Blood controls session transitions, recording order, busy guards, shortcuts, model routing, silence and duration bounds, live prefix commitment, spoken output, per-app profiles and delivery. |
| Extended tools | Blood controls meeting ordering, speaker segmentation, summary reduction, retention eligibility, preference migration, model download policy, release selection, prompts and idle installation decisions. Swift still coordinates asynchronous jobs, handles errors and persists files. |
| Native boundaries | Swift handles the AppKit delegate, target/action callbacks, permissions, CoreAudio and AVFoundation, AX, Keychain, Vision, ScreenCaptureKit, file panels, drawing, updater verification and worker lifetimes. C++ workers run Sherpa, transcribe.cpp and LiteRT-LM. The compact HUD and platform services reuse parent Swift source. |

## Build and test

Use Apple Silicon macOS with Xcode command line tools, Bash and Python 3. Keep the parent source tree, sounds, and `../.aurascribe/tools/aurascribe-transcribe`. On first build the staging script needs the existing Flutter release under `../build/macos/Build/Products/Release/AuraScribe.app`. It copies only native libraries and the icon to `../.aurascribe/blood/runtime`. Subsequent builds use that cache. Rerun `./tools/stage-runtime.sh` after a native runtime upgrade. Generated service adapters depend on the parent source layout. A clean checkout without these dependencies is insufficient.

```sh
./tools/bootstrap.sh
./build.sh
./tools/test.sh --gui
python3 tools/compare.py --runs 3 --settle 8
./tools/package.sh
```

Bootstrap verifies the compiler archive and resolves the pinned GGUF dependency in temporary storage. Repeat it if the system clears that storage. Build verifies Sherpa and LiteRT headers. The ad-hoc local DMG references this checkout by absolute path. It has no model files or recordings and is unsuitable for distribution. Building does not install the virtual microphone driver.

Tests require the installed Moonshine and Parakeet v3 weights and `../.aurascribe/benchmarks/memory/fixture.wav`. GUI tests use real AppKit windows with a fixture and save a General page snapshot under the private temporary directory. Close both apps before running. The optional `./tools/ax-test.sh` uses a temporary child editor, the system clipboard and Accessibility, and tests focus-change rejection. Do not type or use the clipboard during this probe.

## Privacy and acceptance

Existing shared weights are read from the parent project. Additional models, reports, inference caches, meetings, captures, optional history and temporary files live under `../.aurascribe/blood/`. Preferences and Keychain use separate Blood identifiers. Importing Flutter preferences is optional and partial. Blood stages supported preferences, vocabulary, keyboard model assignments, commands and compatible profile steps before saving. It skips tokens, permissions and shortcut assignments. Review imported profiles in Playground. History merge is opt-in. Forced termination can leave temporary files. Remove project data only after reviewing it.

Get consent before recording meetings. Audio tracks are separate and limited to one hour. Add a title in the recording consent dialog. The Markdown and JSON transcripts order segments by track start and clip offset. Speaker analysis applies to system audio. Reprocessing creates versioned files. Use **Open meeting notes** and select a transcript Markdown file to regenerate a summary without decoding audio again. Save the new notes from the editor. Retention defaults to keeping everything. A configured retention period moves eligible completed Blood folders to Trash at launch or before recording. Screenshots persist until removed. Speaker analysis, grammar and summaries require additional weights. Automatic update checks, downloads and idle installation are opt-in. Installation requires a newer same-team Developer ID signed app.

See [Flutter feature coverage](PARITY.md), [local results and remaining gates](RESULTS.md) and [third-party notices](../THIRD_PARTY_NOTICES.md). Review runtime and model licenses before redistribution.

## Measure a real session

Run one app at a time. Start the chosen app, select the same model and memory settings, run the corresponding command and dictate the same phrase during each sampling window.

```sh
python3 tools/profile.py blood --seconds 30
python3 tools/profile.py flutter --seconds 30
```

To sample both fixture decodes automatically with the Blood app closed, use `python3 tools/profile.py practice`. The profiler records numeric root and simultaneous process-tree RSS under `.aurascribe/blood/reports`. Sampling can miss short spikes, and shared pages can be counted twice in RSS. The separate comparison script measures physical footprint at idle and peak worker RSS independently.
