# Native 0.2.1 • ChatGPT and Parakeet

## External delivery

The affected Mac ran ChatGPT under com.openai.codex. Native 0.2.0 reported a completed transcript with failed insertion. A focused ChatGPT window initially returned no focused AX element. AXManualAccessibility was unsupported. After the AXEnhancedUserInterface request timed out, the renderer eventually reported enhanced accessibility and a focused AXTextArea. The blank composer exposed a single newline.

With the enhanced tree available, a simulated Option hold and a speaker-to-microphone sentence reached the actual ChatGPT field on 0.2.0. The editor changed 1,487 ms after release. All clipboard item types and bytes matched the original 168 ms later. The final two words were misrecognized. Test text was removed after checking the contents and selection. Nothing was submitted.

The 0.2.1 host requests that tree when ChatGPT becomes active and retries acquisition for up to 2.5 seconds while the original window stays focused. A change of application, a click or keystroke while waiting for a field, or a missing target blocks automatic delivery. It never pastes blindly into a window. Use **Paste last dictation** after focusing the intended field if delivery fails. **Playground** shows transcription time and, for clipboard delivery, dispatch timing. Dispatch does not prove that a recipient consumed the paste.

This is an ad hoc build. After relaunch, 0.2.1 reported microphone access and no Accessibility access even with the prior switch on. Refresh the entry for this exact bundle in System Settings → Privacy & Security → Accessibility. Check **Playground** for Accessibility ready. The new automatic path still needs the same external test after permission is restored.

## Timing and memory

English Parakeet v3 without custom hints or live typing now begins loading the isolated worker while recording. The child waits on a pipe for the finalized WAV. It exits after each clip. Launch with the temporary preference `-deferModel YES` to load only after stop. No worker is retained across dictations.

| Three completed private-editor microphone trials | Load during recording | Load after stop |
|---|---:|---:|
| Stop to text in ms | 1784, 558, 550 | 2942, 779, 650 |
| Median stop to text | 558 ms | 779 ms |
| Median RSS immediately before stop | 426.2 MiB | 104.1 MiB |
| Median peak process-tree RSS | 1198.2 MiB | 1258.4 MiB |
| Median RSS a second after text | 62.1 MiB | 70.4 MiB |

Each batch used a dedicated process and the same synthetic phrase played into the built-in mic. The editor checked growth, not wording. The early series ran first. A first deferred series delivered one edit at 2,833 ms, then returned no speech on the second attempt. The complete deferred rerun recreated the sound object per trial. Audio conditions, order, filesystem cache and memory pressure can affect this small sample. RSS can double-count shared pages. The main cost of early loading is increased residency during speech.

On the existing WAV, `python3 tools/live/worker.py` compared identical output across six alternating runs. Deferred timings were 2675, 723, 731 ms. Early timings were 682, 692, 682 ms after a two-second head start. Earlier instrumented worker runs measured startup and model load at 942 and 120 ms, first session plus decode at 1781 and 683 ms, then repeated decodes at 605–758 ms. These are separate measurements. The private editor bypasses the external clipboard path.

## Package checks

Full builds check official GitHub release metadata, caching successful results for 24 hours. Use `AURA_OFFLINE=1 bash build.sh` to skip or `python3 tools/check_versions.py` to refresh manually. Fast builds and the running app do not poll. No automatic binary replacement occurs. On 23 December 2026, [Blood](https://github.com/anomalyco/blood/releases/tag/v0.0.19) matched 0.0.19. [transcribe.cpp](https://github.com/anomalyco/transcribe.cpp) had advanced from 7045d1c to 5700f12 on its default branch. [Sherpa](https://github.com/k2-fsa/sherpa-onnx/releases/tag/v2.0.4) and [ONNX Runtime](https://github.com/microsoft/onnxruntime/releases/tag/v1.32.0) had newer releases than the bundled 1.13.2 and 1.24.4. The tested pins were retained. The Parakeet GGUF path uses transcribe.cpp. Sherpa and ONNX Runtime updates need separate ABI and output validation.
