# Controlled fixture comparison

Apple M1, 8 GiB, macOS Darwin 27 arm64. [Raw measurements with hashes](measurements.json) · [runner](compare.py) · [table validation](results.py)

Three fresh launches per arm in rotating order. Values below are median (min–max). All measured applications had zero child processes when idle. A pre-existing Blood + Swift settings process was left alone and excluded from all three process trees. File caches were not flushed.

| Measurement | Flutter | Blood + Swift | Swift-free lab |
|---|---:|---:|---:|
| Idle physical footprint, MiB | 40.5 (40.2–40.5) | 15.4 (15.4–15.4) | 12.7 (12.7–12.8) |
| Idle tree RSS, MiB | 119.5 (109.6–119.8) | 75.7 (75.6–75.7) | 46.9 (46.9–46.9) |
| Moonshine cold, ms | 534.0 (480.0–692.0) | 504.0 (497.0–676.0) | 515.0 (502.0–624.0) |
| Moonshine peak RSS, MiB | 241.4 (241.3–241.4) | 234.5 (234.5–236.6) | 234.5 (234.3–234.7) |
| Parakeet cold, ms | 856.0 (851.0–2904.0) | 853.0 (853.0–2762.0) | 872.0 (861.0–2572.0) |
| Parakeet peak RSS, MiB | 1223.7 (1157.3–1224.5) | 1227.3 (1111.8–1227.9) | 1224.4 (1163.8–1225.1) |

All six three-way transcript comparisons matched after trimming outer whitespace.

| Engine | Setup ms | Three decodes ms | Baseline MiB | After third MiB | 1 s after free MiB |
|---|---:|---:|---:|---:|---:|
| moonshine | 346.8 | 89.9, 87.8, 86.2 | 2.0 | 227.3 | 227.1 |
| parakeet | 169.9 | 672.8, 748.4, 606.1 | 1.8 | 452.5 | 114.3 |
| whisper | 257.6 | 1082.6, 1048.7, 1039.9 | 1.2 | 187.0 | 69.6 |

## What each number measures

- **Idle.** Same parent project's measure_memory.sample, using ps and vmmap eight seconds after launch. Flutter release, hybrid release with --measure, and a Swift-free menu-only shell with no model loaded. The shell omits settings, login, dictation, worker and update services. Its 2.7 MiB difference from the hybrid is not a measurement of the Swift runtime. The independent raw ObjC dispatch probe is a different binary.
- **Cold.** Each isolated invocation runs under /usr/bin/time -l with the same wall clock around the command and maximum RSS for that process. Includes process start, model loading, WAV reading, decoding and teardown. Excludes UI, recording, grammar, text delivery, and interprocess scheduling from a menu app. The lab is an executable linking each C API directly into its own address space. The Flutter and hybrid columns use their actual bundled worker executables. This measures their inference paths rather than the language of the parent UI.
- **Inputs.** One 6.625 s mono 16 kHz PCM16 fixture, 106,000 samples. Moonshine Tiny INT8 uses the same four ONNX graphs plus tokens on CPU with two threads. Flutter uses Dart AOT, hybrid uses C++, lab uses Blood with Sherpa. Parakeet v3 Q8_0 uses transcribe.cpp on CPU with two threads, English and context 2048. Flutter and hybrid use their bundled executables, which have distinct hashes. Lab uses local static archives. No claim of identical builds. A three-way Whisper baseline was unavailable, so only its in-process lifecycle is reported.
- **Warm lifecycle.** One extra lab process per engine. Marker 0 precedes WAV parsing. Setup includes reading the WAV and loading the model. Parakeet session creation falls in the first decode. Markers 2–4 time three consecutive decodes with a retained model. The test waits one second, releases the model, samples immediately and again one second later. Footprints here come from task_info TASK_VM_INFO, not peak RSS. Each engine repeated its own text across all three calls after whitespace trimming. No transcript is in the checked-in data.
- **Limitations.** Three runs give poor tail estimates. In particular all Parakeet arms exhibited large cold outliers. The observed cold differences do not establish a speedup. No microphone-to-editor latency, CPU energy, sustained stream, simultaneous full-app peak or memory-pressure event was measured. The mic and callback probes are independent tests.

**Interpretation.** Warm Moonshine reached about 88 ms while its process retained about 227 MiB after freeing the recognizer. A reusable child with idle exit gives the caller control over reclamation. Parakeet recovered much of its footprint but left about 114 MiB, and its peak RSS exceeded 1 GiB. Whisper left about 70 MiB. These residuals can include allocator caches, runtime state and mapped resources. They do not demonstrate a leak. Prefer explicit process retirement in low-memory mode and measure again after integrating a complete menu host.
