# Native verification results

AuraScribe Native 0.2.0 was compared with the installed Flutter release and Blood + Swift build on the same Apple silicon Mac. The [0.1.0 measurements](v0.1.0.json) and two earlier development runs are retained for reference. The interactive Native practice instance stayed open during comparison. Each idle sample measures only its new instance and children.

## Final build

Values are medians with observed minimum and maximum in parentheses. Each application had three launches and three fresh worker processes per measured model. Launch order rotated across rounds. A fresh process can still benefit from the OS file cache.

| Measurement | Flutter | Blood + Swift | Native |
|---|---:|---:|---:|
| Idle physical footprint, MiB | 40.0 (39.8–40.4) | 15.3 (15.3–15.4) | 14.8 (14.8–14.9) |
| Idle tree RSS, MiB | 119.1 (114.0–119.7) | 75.7 (75.6–75.7) | 73.3 (73.3–73.3) |
| Moonshine cold, ms | 530.0 (476.0–554.0) | 541.0 (498.0–763.0) | 562.0 (511.0–630.0) |
| Moonshine peak RSS, MiB | 241.4 (241.4–241.5) | 234.5 (233.3–241.5) | 234.6 (234.5–235.5) |
| Parakeet cold, ms | 896.0 (843.0–2818.0) | 864.0 (831.0–2475.0) | 861.0 (840.0–2086.0) |
| Parakeet peak RSS, MiB | 1224.9 (1134.1–1225.2) | 1228.2 (1162.0–1228.4) | 1226.8 (1172.7–1227.3) |

All six three-way transcript comparisons matched after trimming outer whitespace.

[Raw final results](measurements.json) include the WAV and model hashes. [Comparison driver](tools/compare.py) and [checks](tools/results.py) are included.

* Idle uses an eight-second sample of newly launched menu apps through the project's measure_memory.py. The native and hybrid apps use --measure with hidden settings. Native skips startup work such as shortcuts, preload and update checks in measurement mode. Flutter uses its release launcher. There were no resident worker children at sample time. A physical footprint is different from RSS.
* Cold latency is elapsed launch-through-exit of the **standalone worker**, measured with a monotonic clock around /usr/bin/time -l. Peak RSS comes from that child's maximum resident set. The same 106,000-sample 16 kHz mono WAV (6.625 seconds) went to each worker. No live capture, microphone setup, UI, grammar, paste or other postprocessing was timed here. Transcript equality trims only leading and trailing whitespace. No ground-truth word error rate was measured.
* Moonshine uses the same tiny INT8 ONNX files and tokens with Sherpa. The Flutter release uses the bundled Dart AOT worker, the hybrid its C++ worker, and Native the Blood Sherpa worker. Parakeet uses the same v3 Q8_0 GGUF, CPU, two threads, English and a 2048 context. The other apps use their transcribe binaries. Native uses the linked transcribe.cpp C API. No weights were converted or downloaded.
* Differences between the two Blood builds are small relative to cold-run variation. The first session had slower Native medians for both models, the second had faster Native medians. The repeated idle footprint reduction versus Flutter is the clearest result. There is no reliable general latency win or consistent reduction in Parakeet peak memory. Three runs cannot establish tail latency or prove sustained behavior.

## Native editor and streaming

The [editor test](tools/practice.py) exercised actual UI delivery. Each estimate covers one local sample action through the next 100 ms completion poll. Process-tree RSS sums the app and its descendants sampled with ps about every 50 ms plus command overhead. Summing RSS can double-count shared pages and sampling can miss spikes. These readings have no equivalent Flutter or hybrid UI run.

| Private editor | Approximate ms | Sampled tree peak MiB | Samples |
|---|---:|---:|---:|
| moonshine | 648 | 371.1 | 8 |
| parakeet_v3 | 2581 | 1218.3 | 35 |
| tiny.en | 630 | 325.5 | 9 |

[Streaming test](tools/stream.py) paced 100 ms blocks of the same WAV. The first Moonshine rolling partial appeared by 2004 ms. Stop to final took 151 ms. The final output equaled the batch output. Parakeet returned the expected cancellation status through the Blood abort callback. A separate Moonshine streaming worker exited 3.9 ms after termination was requested. These are single observations. [Streaming data](stream.json) and [editor samples](practice.json).

## Compatibility

| Engine | Native path | Evidence and limits |
|---|---|---|
| Moonshine tiny INT8 | Blood to Sherpa C API, C config layout. Retained and rolling recognition use the C++ Sherpa worker. | Batch, private editor, streaming, same PID reuse and expiry passed. Expiry test uses a one-second lease. The installed ONNX pack stays in place. No Moonshine Voice pack was substituted. |
| Parakeet v3 GGUF | Blood to transcribe.cpp C API for default English, general CLI for other options | Batch, abort and private editor passed. No assumption that ONNX or a different GGUF implementation accepts these weights. |
| Whisper tiny.en | Existing GGML bin through the transcribe.cpp C ABI | Private editor passed. No three-way Whisper timing claim. No separate Homebrew plug-in dependency. |
| Gemma and Nemotron | Excluded from the 0.2.0 model selectors and tests | No downloads. No Gemma executable or LiteRT frameworks bundled. |
| Other catalog and imports | GGUF inspection, general transcribe helper | Compiled. Individual uninstalled families unverified. |
| Local text actions | Blood output rules | Case conversion, spoken formatting, vocabulary and replacements. Generative commands and summaries are excluded. |
| Speaker tagging and VAD | Sherpa diarization with segmentation and embedding models, amplitude endpointing | Timeline tested using two fixture tracks without diarization. No neural VAD or real speaker test. |

## Interactive launch

The earlier build waited inside mkdirat before AppKit launch. It eventually entered the event loop. The exact reason for the filesystem delay was not established. Native 0.2.0 starts the practice UI before checking project access, then prepares storage in the background and enables recording. Launch Services started the signed bundle and the same PID reported a visible, ready practice window with three installed models. [Launch and input evidence](live-check.json) records the initial permission state and the later microphone result separately.

The approved one-second input check returned 15,823 converted frames at 16 kHz. The writer was disabled. No live speech was saved or decoded. Recognition, end-to-end editor delivery and comparison were tested with the existing WAV. Accessibility was off at launch. External injection was not tested.

## Release checks

Blood 0.0.19, compiler 54f5e63e. Blood check and lint exited successfully for core, sherpa and inference. Lint emits advisory messages including Boolean flags, adjacent string arguments and audio dependency record sizes. The test runner reused cached passing results on the final build. [Phase status and outstanding gates](README.md).

```text
ok: check
ok: check
ok: check
ok listed=0 picked=31 executed=0 passed=31 failed=0 skipped=0 refused=0 cached=31
{'firstObservedPartialMs': 2004, 'stopToFinalMs': 151, 'exact': True, 'callbackCancelled': True, 'terminateMs': 3.9}
12 pages, 29 menu items
Live prefix, nonactivating panel and ordered transformations OK
moonshine editor 106 characters
parakeet_v3 editor 105 characters
tiny.en editor 107 characters
In-app three-model comparison and sampled worker memory OK
Ad hoc replacement rejected before mounting
Partial transfer resumed and verified offline
111 selectors resolved
Unique pasteboard restore, concurrent copy guard and Carbon registration OK
Synthetic 48 to 16 kHz capture conversion and meter OK
History deletion, staged preferences and Vision OCR OK
Two-track alignment, checkpoint and prior version OK
Retained worker reuse and idle release OK
All practice transcripts delivered without clipboard or history.
{'moonshine': {'approxMs': 648, 'samples': 8, 'sampledTreePeakMiB': 371.1}, 'parakeet_v3': {'approxMs': 2581, 'samples': 35, 'sampledTreePeakMiB': 1218.3}, 'tiny.en': {'approxMs': 630, 'samples': 9, 'sampledTreePeakMiB': 325.5}}
```

## Prior comparison sessions

[First record](first-run.json)

| Measurement | Flutter | Blood + Swift | Native |
|---|---:|---:|---:|
| Idle physical footprint, MiB | 40.1 (39.8–40.2) | 15.3 (15.2–15.5) | 14.7 (14.2–14.7) |
| Idle tree RSS, MiB | 119.3 (107.4–119.4) | 75.7 (75.5–75.8) | 73.1 (72.2–73.1) |
| Moonshine cold, ms | 519.0 (513.0–677.0) | 507.0 (492.0–684.0) | 524.0 (512.0–621.0) |
| Moonshine peak RSS, MiB | 241.5 (241.3–241.5) | 234.6 (232.9–234.6) | 234.5 (234.5–234.7) |
| Parakeet cold, ms | 912.0 (868.0–2755.0) | 879.0 (859.0–2880.0) | 963.0 (850.0–2856.0) |
| Parakeet peak RSS, MiB | 1141.6 (1119.5–1224.4) | 1180.1 (1104.6–1228.4) | 1227.7 (1118.1–1227.9) |

All six three-way transcript comparisons matched after trimming outer whitespace.

[Second record](second-run.json)

| Measurement | Flutter | Blood + Swift | Native |
|---|---:|---:|---:|
| Idle physical footprint, MiB | 38.2 (38.2–38.6) | 14.9 (14.8–15.0) | 14.3 (14.2–14.4) |
| Idle tree RSS, MiB | 100.8 (61.5–101.9) | 70.2 (67.5–71.8) | 69.3 (68.7–73.0) |
| Moonshine cold, ms | 703.0 (609.0–741.0) | 593.0 (582.0–754.0) | 554.0 (547.0–665.0) |
| Moonshine peak RSS, MiB | 239.4 (230.2–241.5) | 234.2 (234.0–234.7) | 235.1 (233.9–235.5) |
| Parakeet cold, ms | 1221.0 (1034.0–2935.0) | 1170.0 (993.0–2903.0) | 1134.0 (875.0–3229.0) |
| Parakeet peak RSS, MiB | 1008.3 (961.4–1152.5) | 1123.1 (1101.0–1192.7) | 1036.5 (957.5–1228.1) |

All six three-way transcript comparisons matched after trimming outer whitespace.
