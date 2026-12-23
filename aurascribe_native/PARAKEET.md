# Parakeet on Apple silicon • Native 0.2.2

The direct Blood worker uses four CPU threads for Parakeet and retains the existing half-precision convolution weights in the mapped GGUF. The previous CPU loader promoted these already stored values to float32 in a second buffer on every load. The change removes that copy. It changes arithmetic precision for those operations, so identical text on the tested samples cannot guarantee identical text on every recording. No model files were converted. The pinned transcribe.cpp source, Flutter, Blood + Swift and the shared runtime archive were left intact.

The [loader build step](tools/parakeet_arm64.py) checks the pinned source revision and file digest before changing one object in the Native worker's private archive. Revalidate on a dependency update. The [Blood session](inference/main.blood) and [C bridge](inference/config.c) keep Whisper at two threads. Custom vocabulary and other routes that use the general transcribe executable are unchanged. Worker isolation, cancellation, loading during capture and per-clip release are unchanged.

## Controlled comparison

On the M1 MacBook Air with 8 GiB RAM, each worker loaded the same Parakeet v3 Q8_0 file. The [comparison script](tools/live/parakeet.py) alternated execution order, allowed a one-second head start during simulated recording, and measured time from finalized input to worker exit. Each run used a new process. Peak RSS came from wait4, including file-backed pages. All nine raw outputs were byte-identical across versions. These measure consistency with the previous recognizer. Silence and noise gave empty results on both.

| WAV | 0.2.1 ms | 0.2.2 ms | 0.2.1 peak MiB | 0.2.2 peak MiB |
|---|---:|---:|---:|---:|
| fixture.wav | 721 | 367 | 1146.9 | 878.2 |
| phrase.wav | 338 | 206 | 1146.1 | 860.3 |
| jobs-silence.wav | 745 | 308 | 1156.3 | 870.3 |
| fleurs-en.wav | 1092 | 595 | 1177.6 | 897.6 |
| jfk.wav | 1092 | 614 | 1185.8 | 899.8 |
| noise.wav | 1471 | 784 | 1204.1 | 914.0 |
| multitalker-2spk-mix.wav | 1383 | 745 | 1200.9 | 911.1 |
| dots.wav | 3619 | 2028 | 1255.3 | 1119.3 |
| product-names.wav | 6380 | 3637 | 1394.0 | 1115.1 |
| **Median** | **1092** | **614** | **1185.8** | **899.8** |

The final matched set reduced median worker latency by 43.8% and median peak RSS by 24.1%. All nine final pairs improved both metrics. An exploratory build had one higher RSS sample on product names (1113 vs 1055 MiB), so the observed reductions are not guarantees. The initial 2/3/4/6-thread screen favored four threads. Separately, on the second seven-clip run, four threads with the original loader gave 621 ms and 1182 MiB versus 574 ms and 898 MiB with the adjusted loader. The same two-thread baseline was 1053 ms and 1181 MiB.

## Live ChatGPT desktop comparison

Five trials each, original first, optimized second. Same built-in microphone, speaker fixture, real ChatGPT composer, simulated Hold Option, approximately 4.55 seconds per hold. Silence detection was disabled for both processes so the stop event was always the release. Each trial launched an isolated worker while capturing. All timing is wall time including AX observation delay. The tester sampled only Native and its children, excluding ChatGPT and the tester. RSS can double count shared pages and sampled peaks can miss brief spikes.

| Median | 0.2.1 | 0.2.2 |
|---|---:|---:|
| Release to worker exit | 1032 ms | 462 ms |
| Release to ChatGPT edit | 1090 ms | 518 ms |
| Edit to clipboard restoration | 193 ms | 198 ms |
| Total peak RSS | 1135.0 MiB | 903.5 MiB |
| Worker peak RSS | 1093.9 MiB | 858.5 MiB |
| RSS just before key release | 381.7 MiB | 182.1 MiB |
| Host peak RSS | 44.6 MiB | 49.9 MiB |
| RSS before shortcut | 42.0 MiB | 48.4 MiB |
| RSS one second after worker exit | 42.0 MiB | 47.4 MiB |

Release to visible text took 1950, 621, 1373, 1090 and 702 ms before, then 1783, 532, 518, 469 and 495 ms after. The first use remains slower. Peak combined RSS dropped 20.4%. Host-only and post-worker RSS were higher in this session. The post-worker median was below the optimized session’s starting median. The worker exited in every trial. This sample does not establish lower host memory or zero change under all loads.

All ten edits matched the transient clipboard text, retained focus and restored the original clipboard types and bytes. The synthetic phrase matched exactly after case and punctuation normalization in 3/5 original and 5/5 optimized takes. The second original take included extra words. The automatic cleanup guard stopped, so that confirmed test utterance was cleared separately. No chat message was sent. No audio clip remained. The two sets were sequential acoustic takes, so these counts cannot establish an accuracy improvement.

[Trial data](parakeet-022.json) includes the controlled pairs, exploratory runs and live samples. In screening, long is a repeat of the seven short samples, extended contains the two longer clips. The installed app was restarted without timing overrides with both permissions and Hold Option confirmed. All 32 Blood tests and the Native app smoke suite passed.

## Repeat

Run from aurascribe_native on the same Mac with its original staged runtime, source and weights available. To rebuild use `bash build.sh`. To compare two archived worker binaries place them under different names and run `python3 tools/live/parakeet.py /path/to/base /path/to/optimized`. The script reads local fixtures, creates a synthetic phrase if absent, and fails on changed output. A cold run can vary with OS file caching. The [live procedure](tools/live/CHATGPT_TEST.md) requires a blank composer. Use the same temporary launch argument `-silence NO` for each comparison, then restart normally.
