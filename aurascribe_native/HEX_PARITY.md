# Hex macOS comparison and AuraScribe Native 0.3.0

This Apple silicon candidate builds with Blood 0.0.19 and targets macOS 15.5 or later. The reference is the [official Hex dev checkout at 7612bca](https://github.com/anomalyco/hex/tree/7612bcada4a9593a53ec1d4fcf152ea4a64a797c). Its manifest says 3.9.1. The [README](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/README.md) also describes unreleased capture behavior. The matrix includes those Labs and the [3.9.0](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/docs/releases/3.9.0.md) and [3.9.1](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/docs/releases/3.9.1.md) changes. It tracks workflows, not pixel or protocol equivalence.

## What to try

Use one running Native copy. The test DMG is [here](build/AuraScribe-Native-0.3.0-local.dmg). Keep the project volume mounted. This is an ad hoc build with the same identifier and private data directory as 0.2.2. Replacing the executable can require fresh macOS Accessibility, Microphone and Screen Recording permission. The development and test runs did not replace the installed app or reset permissions.

- Open the N menu and Settings. Use ⌘K in the app to find a page. Assign shortcuts in General. Existing five-action mappings are accepted. New capture chords start off to avoid taking system shortcuts.
- In Capture & annotate, use Copy area only for a clipboard image without saving or collecting history. Copy text performs local Vision OCR on the selected pixels. Empty recognition leaves the clipboard alone. If the clipboard changes during recognition, invoke Copy text again within 30 seconds to recover the result.
- Ordinary screenshots default to save, copy and quick access. Private history is opt-in. If all visible actions are disabled, an ordinary screenshot falls back to copy. Set the open action to Markup or Pin. Use P, A, B, T, R or C while the canvas has focus. Apply opens an edited copy on a card. Save or copy that version. **Redaction and crop leave the original export, prior clipboard, private history and original markup sidecars intact.** Only share the flattened result. Use Markup and OCR notes to retain editable strokes beside an original.
- Screen recording captures the display under the pointer. Choose audio sources before recording. Draw while recording adds a pen, arrow, box, pointer, undo, clear and stop bar. The bar may appear in the video. Microphone and system audio default off. Use the menu to stop. Movies are saved as MP4 in the project. Review and trim through QuickTime Player.
- Meetings lets you import an audio or video file up to one hour. The local copy contains decoded audio, transcript, notes and segment offsets. Meeting retention applies. Pause omits incoming audio buffers and mute writes silence for the microphone. The wall-clock limit still applies and microphone permission remains active. Get consent before recording or importing.
- Speech models assigns an installed model to an application. The app match takes precedence over the current keyboard mapping at dictation start. Enable website matching in Output to use an exact host, for example `!site:example.org | lowercase`. This needs an accessible web area in the focused element's ancestry. If the host is unavailable, normal app and default rules apply. The URL is not saved.
- History remains opt-in. Original transcripts require a separate switch. Use Copy entry for the original or processed text when both are present. Earlier entries are unchanged. Shortening retention asks for confirmation. Statistics count only retained entries.

## Output privacy

Speech recognition uses local weights. The two following integrations are optional and disabled until explicitly configured. Raw mode bypasses Output.

- Output → Output script approves an executable. Add `* | script` or scope it to an app. The executable receives text on standard input and must return UTF-8 on standard output. It runs with the user's permissions, including potential network access. The host checks approval and file digest, polls a ten-second deadline and limits accepted output to 1 MiB. The approval covers the executable itself, not its imported dependencies. No shell interpolates the dictated text. Only use a trusted program.
- Labs → Enable OpenCode permits the configured default provider to receive text for grammar, translation, instructions and explicitly requested transcript summaries. That provider can be remote. The adapter uses an already-running loopback V2 service with a private password-bearing registration, checks PID and version and refuses redirects. It does not install or start OpenCode. Examples include `* | grammar`, `com.apple.TextEdit | translate French` and a personal command `Shorten => instruction Make this concise`. Grammar may retain the original if the provider is unavailable. The integration uses the [one-shot contract](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/docs/opencode-compatibility.md). The model catalog, other service channels and older fallback endpoints remain open.

## Coverage and remaining differences

| Area | Available in Native 0.3.0 | Remaining Hex behavior or verification |
| --- | --- | --- |
| Dictation | Hold and toggle modes, raw shortcut, insertion target checks, clipboard restoration, repeat paste, practice, feedback and live typing | Full modes, multiple per-mode triggers, automatic language constraints, screen context, advanced HUD and a searchable split Paste Last panel. Live ChatGPT evidence belongs to 0.2.2. |
| History and settings | Search, copy, delete, optional original, counts, retention and settings page search | Full stats, direct setting-row jumps, localization, calendar integration and [managed feature locks](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/site/public/docs/admin.md). Existing history cap is 100. |
| Speech | Reused existing Parakeet v3, Whisper tiny.en and Moonshine. GGUF import and model tray picker retained. Keyboard and foreground app selection, vocabulary and replacements | No equivalent validation of every engine, variant, language detector, word timing or streaming mode. Gemma and Nemotron remain excluded by request. |
| Output | App and optional website profiles, script executable, OpenCode text steps and selection commands | Hex [embedded TypeScript transforms](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/site/public/docs/transforms.md), named mode editor, full provider controls and live provider tests. |
| Stills | Area, window, display, OCR, frozen selection, timer, coordinates, Finder icon exclusion option, 1x, PNG/JPEG, window shadow, markup, cards, pin, sharing and history | One display per selection. Window capture uses the system picker. Custom window backgrounds and padding, toolbar positions, system shortcut takeover and restore, configurable export folder and complete history UX remain open. |
| Storage | Private still history defaults off. Retention defaults to seven days with 1, 3, 7 or 30 days, 500 images and 512 MiB maximum. Clearing private history preserves exports. | Unsaved screenshots use image bytes without a file URL. No full temporary-file lease manager. Check Finder icon handling, timers, multiple displays and card lifetime on hardware. |
| Video and Annotate | Independent ScreenCaptureKit recorder, optional mic and system audio, frame rate, resolution, H.264 or HEVC, live drawing, copy and card actions | No integrated timeline, camera, quality slider, replay buffer, area/window recording, managed recovery bundle, or [Hex annotation packages and routing](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/docs/hex-annotation.md). Saving is always on. Check hardware muxing, overlay behavior and recording interruption. |
| Meetings | Separate tracks, optional speaker segments, pause, mic mute, import, search, stored notes, summary on request and reprocessing | Automatic call detection, calendar, tags, live notes, generated topic chapters, provider options and advanced speaker identity remain open. Search uses weighted text matches. It lacks Hex's fuzzy BM25 index. |
| Local tools | File CLI, meeting commands, opt-in HTTP WAV transcription, TypeScript client and read-only MCP | No complete [CLI control surface](https://github.com/anomalyco/hex/blob/7612bcada4a9593a53ec1d4fcf152ea4a64a797c/docs/cli.md), agent setup, API processing, live streams, automatic service discovery or wire-compatible SDK. |
| Packaging | Offline build, signed local test image contents and existing verified-update checks | Ad hoc local signature only. No notarization, production updater validation or clean-account acceptance. |

## Developer tools

Run from this directory after building. Headless commands do not start the tray app. The existing project must be accessible. The selected model must already be installed.

```sh
app="build/AuraScribe Native.app/Contents/MacOS/AuraNative"
"$app" status
"$app" transcribe ../.aurascribe/benchmarks/memory/fixture.wav --model parakeet_v3 --json
"$app" meetings list
"$app" meetings search "planning"
"$app" meetings show MEETING_UUID
"$app" meetings import /path/to/recording.m4a
"$app" mcp
"$app" serve parakeet_v3
```

The media reader uses the first macOS-decodable audio track and 25-second inference chunks. Offsets are clip boundaries. The read-only MCP process uses newline-delimited JSON-RPC over stdio. It exposes list_meetings, search_transcripts, get_transcript, get_meeting_notes, get_chapters and Markdown meeting resources. Chapters come from stored second-level Markdown headings. Authorize only trusted clients because they can read meeting contents.

The separate foreground service binds to 127.0.0.1 on an ephemeral port. Its first stdout line contains the port, secret token and selected model. Keep this line private. POST /transcriptions accepts a bearer token and a canonical 44-byte-header mono 16 kHz signed PCM16 WAV up to 30 seconds. Requests run sequentially. Stop the service to revoke the token. See [client.ts](sdk/client.ts). The tray app never starts this listener.

Blood owns the settings, toolbar and card controls, action routing, output rules, retention limits, search ranking, transcript filtering and request validation. Objective-C remains substantial for AppKit, device callbacks, media, process management, Foundation JSON and socket handling. No Hex binaries or Swift files were bundled.

## Candidate verification

Rebuild from this directory with the existing project-local dependencies. The DMG is the delivery artifact. The staging .app is archived as a .bundle to prevent a second launchable copy from conflicting with 0.2.2.

```sh
AURA_OFFLINE=1 bash build.sh
mkdir -p build/hex-evidence
AURA_EVIDENCE=build/hex-evidence bash tools/verify.sh
bash tools/package.sh
```

- Blood 0.0.19, 38 passing tests, 3 package checks and 129 Objective-C selectors resolved. Lint completed with advisory findings including multiple boolean parameters. The integration run exercised 13 settings destinations, 34 idle menu items and three speech workers. Code signing and the direct linked-library audit passed. The bundle contained no model weights, Swift source, Dart runtime or Flutter.
- The Parakeet decoder, file CLI and authenticated loopback API agreed on the 105-character result from a 6.625-second WAV. The TypeScript client agreed on length and duration. Bad credentials and malformed audio were rejected. A separate generated MP4 with a 48 kHz stereo AAC track yielded 105 characters, with 6,484 ms decoded from a 6,485 ms audio track. Exact text equality for that lossy conversion was not asserted.
- The app test used an isolated project directory, generated images, synthetic samples and a unique pasteboard. It checked PNG and JPEG output, crop dimensions, opaque black pixels, undo, history expiry, card creation, toolbar action selection, Vision text recognition, shortcut registration, concurrent clipboard writes, script permissions and import/search of fixture meetings. macOS logged a sandbox extension warning during the synthetic image pasteboard test. The image byte and file URL assertions passed. Cross-application consumption of those file URLs remains unverified.
- Meeting pause/mute checks exercised control state. OpenCode tests used synthetic registrations only. No desktop pixels, microphone input, user meeting contents or live provider requests were required. No new live ChatGPT comparison was performed. There is no performance or accuracy parity claim for other applications.
- [Test output](hex-030-verification.txt) and [release checksum](hex-030.sha256) accompany this report. The existing 0.2.2 executable and four workers matched the prior SHA-256 manifest. The new DMG passed hdiutil verification.

### One fixture run

The test measured the time between editor harness milestones and sampled summed RSS of the app and children. Startup, polling and UI work are included. These measurements cannot establish live speech-end-to-insertion latency, physical footprint or a performance difference with 0.2.2. Sampling can miss peaks and count shared pages multiple times.

| Worker | Approximate editor interval | Peak sampled process-tree RSS | Samples |
| --- | ---: | ---: | ---: |
| Moonshine | 873 ms | 326.0 MiB | 9 |
| Parakeet v3 | 2,464 ms | 919.7 MiB | 33 |
| Whisper tiny.en | 728 ms | 325.7 MiB | 9 |

In a separate paced Moonshine run the first observed partial arrived at 2,008 ms and the final result 118 ms after stop. It matched the batch result. The Parakeet callback cancellation check passed.
