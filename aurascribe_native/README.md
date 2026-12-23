# AuraScribe Native

[Download Native 0.3.4](https://github.com/iamudesharma/dictator/releases/tag/native-v0.3.4) · [Installation](INSTALL.md) · [Dictation comparison](DICTATION_033.md) · [Hex comparison](HEX_PARITY.md) · [Parakeet tests](PARAKEET.md)

The 0.3.4 popup follows the microphone with a waveform while listening and shows a spinner during transcription. It preserves live text and does not take keyboard focus. The 0.3.3 comparison predates this UI update.

![Listening waveform](docs/listening.png) ![Transcription progress](docs/transcribing.png)

Independent macOS test app for the [six-phase study](../blood_lab/README.md). The [evidence and performance report](RESULTS.md) describes the measured workload. **Keep the other two releases.** The native app is suitable for local comparisons. Full production parity remains open.

See [Native 0.2.1 measurements and ChatGPT delivery](CHATGPT.md) for the earlier test scope.

## Speech models in 0.3.2

Open **Settings → Speech models → Browse all models**. A checkmark marks the active model. An arrow and a decimal MB count indicate missing files. Choosing a download asks for confirmation before fetching anything. Imported GGUF files share this picker. Native stores downloads in the project and reuses matching files from the shared project directories.

The [Hex catalog](https://github.com/anomalyco/hex/blob/8c6fd7d8a8018721ef998de0ed7ef4aa3e610138/src/transcription/artifacts.rs) adds Cohere Transcribe 2, Cohere Transcribe 2 Nano, Qwen3-ASR 1.7B, Fluid Speech Pro, Orukeet, Granite Speech 5.0 and KB-Whisper Medium. KB uses Swedish and NB uses Norwegian. Apple Speech is a separate system option. Choosing it requires Speech Recognition permission and local support for the selected language. Auto uses the current locale with Apple Speech. Network fallback is disabled.

The seven downloads use a [separate transcribe.cpp build](tools/hex_runtime.sh) pinned to [Hex’s runtime revision](https://github.com/anomalyco/transcribe.cpp/tree/e5570b1e4584eacfb075d245366dc22a940e0f6e). The initial build requires CMake and the verified source archive under build/hex-models, which the build fetches when absent. Existing Parakeet, Moonshine and Whisper workers remain separate. No model download runs during the build.

## Menu bar in 0.3.1

Click the wave to start dictation. **Capture** groups screenshots, OCR and screen recording. **More actions** contains raw dictation, selection transforms, meetings, voice filtering and history. Stop controls appear at the top level during a session. Paste and copy appear while the last dictation is available.

Use **Settings → General** for setup, shortcuts and imports, **Speech models** to select or benchmark a model, **Updates** for updates, and **Playground** to export diagnostics. **Test dictation** is at the bottom of the Settings sidebar.

## Try dictation

1. Open **AuraScribe Native.app**. Look for the double wave in the menu bar. The practice window opens first. Access to the project volume is needed for storage and weights. Recording becomes available when the model name appears.
2. Click the model button for **Moonshine**, **Parakeet v3** or **Whisper tiny.en**. Use **Try sample** to insert the existing fixture transcript, or **Compare sample** to run installed speech models sequentially with fresh workers. The comparison displays the transcripts and stores only numeric results and model names in `.aurascribe/native/reports/sample-comparison.json`. The worker RSS is sampled every 25 ms and can miss short spikes.
3. Press **Record**, speak, then press **Stop**. Enable **Live typing** for partial delivery. Practice stays inside the editor and skips clipboard and history. For external typing, use **Settings → General**, grant Accessibility to this build and select an unused shortcut. Global bindings start disabled so they do not conflict with the other apps. Use a disposable editor for the five-second insertion test.
4. **Speech models → Moonshine memory** controls per-clip or retained workers. Keep warm has a 24-hour cap. The Playground WAV benchmark reports app-only lifetime peak RSS separately from the comparison.

This edition omits Gemma and Nemotron from the shipped model catalogs. It has no LiteRT runtime. Personal commands support local operations such as `Product => replacements aura=AuraScribe`. The 0.3.0 candidate offers generative instructions, translation and meeting summaries through an explicitly enabled OpenCode V2 integration. Its configured provider may receive text. Imported command lists skip unsupported operations.

The app uses bundle ID `org.aurascribe.native.blood`, a separate Keychain service, defaults domain and `.aurascribe/native/` under the selected project. It searches that tree, then `.aurascribe/models` and `.aurascribe/blood/models` for weights. Only private models are affected by Clear. Existing files are selected by expected size and complete grouping. Native downloads check size and SHA-256. Import from Flutter is opt-in. The history option merges into Native. Settings import replaces matching **Native** preferences. No importer writes to the other applications.

The previous 0.2.2 test image includes the app and notices. If launched outside the project, choose the directory containing `.aurascribe`. Keep the project mounted. The app is ad hoc signed. It has no distribution signing, notarization or automatic permission inheritance. The optional driver package is opened only by explicit action.

## Reproduce

Run from this directory on Apple silicon with macOS 15.5 or newer, Xcode tools, Python 3.11+ and the pinned Blood compiler. Override `B` with an absolute compiler path if the temporary SDK has moved. The compiler cache and locked Blood packages must be available. See [build.sh](build.sh), [workers.sh](tools/workers.sh) and [catalog.py](tools/catalog.py).

```sh
bash build.sh
bash tools/verify.sh
python3 tools/compare.py
# Supply the report path printed by compare.py
python3 tools/results.py "$(ls -t build/report-*.json | head -1)"
bash tools/package.sh
```

Verification starts a short-lived authenticated loopback service with fixture audio, tests the SDK when Node and TypeScript are present, launches an AppKit test instance, briefly registers and releases a modified F18 shortcut, uses a unique pasteboard and generated image, and processes fixture audio. It needs the three installed models. Comparison launches and exits fresh instances of all three releases and samples processes with macOS tools. It uses the existing Flutter release and Blood + Swift build as-is. It does not terminate pre-existing instances. The raw reports contain sizes, hashes and timings, without transcript text.

The app build reuses the staged icon, Sherpa and ONNX Runtime libraries from `../.aurascribe/blood/runtime`, the existing transcribe.cpp static build and helper in `../.aurascribe/tools`, matching headers in `../.reference/transcribe.cpp` and the project sounds and notices. No Flutter, Swift, CocoaPods or Dart build runs. A fresh checkout still needs these native prerequisites. The build does not fetch models. The test image contains no fixture, settings, tokens, histories or weights.

## Code map and phase gates

| Phase | Implemented here | Verification boundary |
|---|---|---|
| 1. ABI | Blood 0.0.19 static core, generated C header, explicit Objective-C grants, audio and GGUF lockfiles, two Blood worker executables | All three packages checked. Ad hoc deep verification and binary dependency scan passed. macOS 15 host with a macOS 15.5 bundle floor for ONNX Runtime, tested on arm64 macOS 27.0.1 only. |
| 2. Shell | [Blood AppKit](core/appkit.blood), [screens](core/screens.blood), [tray](core/tray.blood), [actions](core/controller.blood), private editor, profiles, searchable history and shortcut choices | Native page clicks, top-level bounds, menu construction, HUD focus, selector resolution, history removal and shortcut registration tested. Full keyboard, VoiceOver, IME and visual review remain. |
| 3. Dictation | [Session](native/Session.inc), [platform](native/Platform.inc), [Blood delivery](core/delivery.blood) and [live text](core/live.blood). Selected input, bounded eight-buffer queue, 16 kHz conversion, energy endpointing, duck/restore, AX pin, paste and Unicode delivery, five-minute recovery | Live microphone conversion, synthetic PCM and private pasteboard passed. External editor, unplug, sleep/wake and permission revocation still need acceptance. |
| 4. Inference | [Blood routes](core/native.blood), [Sherpa](sherpa/main.blood), [transcribe.cpp](inference/main.blood), [worker ownership](native/Engine.inc) and [streaming](native/recognize.cpp) | Three installed models decoded. Rolling Moonshine, abort, worker termination, retained reuse and accelerated expiry tested. No resident inference in the AppKit process. See results for tradeoffs. |
| 5. Product features | [Meetings](core/meeting.blood), [media](native/Media.inc), [commands](core/commands.blood), [storage](native/Storage.inc), [capture](native/Tools.inc), [release policy](core/releases.blood) and [signed update](native/Update.inc) | Two-track fixture ordering and checkpoints, synthetic OCR, preference staging, commands and ad hoc rejection tested. Device and release workflows below still need validation. |
| 6. Review | Independent app, local DMG, reproducible test harnesses, comparative evidence | No cutover. Distribution, sustained pressure and user acceptance remain open. |

## Remaining differences and risks

* Swift-free here means the app and worker source use Blood, Objective-C, C and C++. Blood constructs most of the interface and owns routing, transitions, policies and transformations. Objective-C still owns NSApplicationDelegate, native handles, controls and HUD updates, tasks, device callbacks, storage and some orchestration. The host is substantial. This is not a Blood-only runtime or UI.
* The settings and text-based editors differ from the Flutter widgets. Staged imports cover mapped preferences, pipelines, commands, vocabulary and optional history. Credentials, permissions, all shortcut variants, archived meetings and captures do not migrate automatically. The downloader resumes a project-local partial file after reselecting the model. Range validation and final digest checks passed offline. Live CDN interruption still needs testing.
* Meeting audio via ScreenCaptureKit, microphone echo cancellation, actual diarization, smart selection transforms, signed login, optional HAL routing, markup interaction, network download recovery and Keychain prompts require live checks. Simultaneous headphone monitoring and virtual routing are implemented and require the optional driver for a live check.
* A signed update path checks bundle ID, matching team, version and Gatekeeper on the source and staged copy, retains a backup and attempts restoration on launch failure. Only the ad hoc rejection ran. No update was installed. Validate rollback with two signed test versions before distribution.
* Silence detection uses amplitude and duration. There is no neural VAD or named speaker enrollment. Meeting speaker tags use diarization when its models are available. Physical key events and successful external receipt are distinct from registration and event dispatch. Explicitly test changed focus, secure fields, Chromium and terminal behavior.
* Process exit reclaims the isolated model heap. Real-time capture still allocates tap buffers and uses temporary WAV files. The live path follows a growing PCM file, with periodic Moonshine redecoding. Other non-streaming engines use snapshots for live typing. Stress-test long recordings and power interruptions before relying on cleanup.


## Optional archive transfer

Run `python3 tools/import_archives.py` to count eligible Flutter meetings and screen captures without copying content. Use `--apply` to copy them to the private Native tree. Source files are retained. Deterministic IDs protect edits during repeated imports. A synthetic test covers track times, notes, stroke coordinate conversion and repeated runs. Check imported markup visually because Flutter may letterbox the original preview. No source archives were present at verification time.

## Launch verification

The [launch record](live-check.json) captures a Launch Services test of this bundle. The initial microphone permission was off. The approved one-second check then passed and saved only counts. It did not record speech to disk. External insertion requires separate Accessibility approval.
