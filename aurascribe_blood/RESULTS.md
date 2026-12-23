# Local comparison on Apple Silicon

These measurements compare the existing Flutter release with the Blood 0.0.19 app, including its Swift host. Each app launched independently three times, alternating order. Idle samples were taken eight seconds after launch. Neither app had a model worker running at sampling time. Physical footprint comes from vmmap and is distinct from RSS.

Worker measurements cover a 6.625-second, 16 kHz mono WAV with the same installed weights, including process startup and loading. They exclude the menu app, recording, postprocessing, clipboard and insertion. Both Parakeet paths run the same transcribe.cpp helper. Moonshine compares the Flutter release’s Dart AOT helper with a native C++ helper. Timing differences cannot be attributed solely to the UI language.

| Measurement | Flutter median (range) | Blood median (range) |
|---|---:|---:|
| Idle physical footprint, MiB | 39.4 (39.3–39.5) | 15.2 (15.0–15.4) |
| Idle process tree RSS, MiB | 119.0 (118.9–119.2) | 75.8 (75.5–76.0) |
| Moonshine worker, ms | 476.0 (470.0–659.0) | 604.0 (451.0–710.0) |
| Moonshine peak RSS, MiB | 241.4 (241.4–241.4) | 234.5 (233.3–234.8) |
| Parakeet worker, ms | 883.0 (833.0–2747.0) | 879.0 (853.0–1786.0) |
| Parakeet peak RSS, MiB | 1217.0 (1123.3–1224.8) | 1211.5 (1195.8–1227.7) |

6 of 6 transcript pairs matched after trimming whitespace.
The project-local report is `.aurascribe/blood/reports/compare-1798000885255880000.json`.

The Blood median idle footprint was 61.4% lower. The change in median Parakeet peak worker RSS was -5.5 MiB. Three runs are insufficient to establish a consistent speedup. Process launch, cache state and system load affect these numbers.

A separate practice run sampled the Blood app and its children every 100 ms plus sampling overhead. The highest observed combined RSS was 1,262.4 MiB, including 84.1 MiB for the app at that instant. Sampling can miss peaks. This used the private editor and fixture without a microphone. The local report is `.aurascribe/blood/reports/profile-practice-1798000958043314000.json`.

Reproduce with `python3 tools/compare.py --runs 3 --settle 8` and pass the resulting report path to `python3 tools/results.py`.

## Validation on this build

- Blood check and 26 tests passed. Lint exited successfully with advice about multi-boolean parameters on several functions. Swift emitted SDK deprecation warnings for audio and platform APIs.
- The menu app opened all 12 settings pages. Navigation callbacks, view bounds, modal controls, a focus-preserving indicator and a synthetic revised partial in the practice editor passed. These checks do not establish pixel-level parity with Flutter.
- On an earlier build, an independent native Accessibility probe pasted into its pinned child editor and rejected a second insertion after focus switched fields.
- The real practice editor accepted Moonshine and Parakeet fixture results of 106 and 105 characters. A project-local Whisper tiny.en download passed its digest check and returned 107 characters. No transcript was persisted in the comparison report.
- The stream reader preserved 106,000 PCM samples. Moonshine returned a preview before the end marker, then matched the complete offline transcript. The retained-worker test took 465, 116 and 124 ms in a single three-clip sequence. All results matched the cold reference and the worker exited on the test’s one-second idle timeout.
- The titled two-track fixture ordered system audio ahead of a microphone track delayed by 0.5 seconds and produced Markdown and JSON while preserving an existing notes file. Both tracks were copies of the sample. This exercise bypasses real microphone and system-audio capture.
- The bridge suite used in-memory targets for the 100-entry history cap, failed paste suffix recovery, menu routing, cleanup, update dispatch, multi-pass summary reduction and meeting job selection. The preview WAV produced the same Parakeet transcript as the full file.
- Preference import and model routing were checked using synthetic records. The comparison ran with startup work disabled for Blood. No real Flutter preferences were imported into Blood during these checks.

## Remaining acceptance

Hardware recording, global hotkeys, other applications’ editors, audio ducking and restoration, device routing, screen permissions, voice processing, driver installation, login behavior and sustained use need interactive testing. Gemma, Nemotron, speaker identification and the rest of the catalog were not exercised on this build. A Developer ID build, newer signed release and separate macOS version testing are needed for distribution acceptance.

See [coverage and remaining implementation differences](PARITY.md) for the Swift boundary, selective migration, delivery modes and model retention.

The ad-hoc app passed deep signature verification. The local test image passed hdiutil verification with SHA-256 `71e74a1dc2a803c59abcf7ed3b2b349925208fb2d521da1e9e5071a35baf58c4`.
