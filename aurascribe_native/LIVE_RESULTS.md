# AuraScribe live dictation • 23 December 2026

On this M1 MacBook Air, Swift-free Native delivered the nine-word phrase to another application and restored its clipboard on every uninterrupted measured attempt. Both other releases recorded and ran Parakeet, but their Accessibility checks failed. Their end-to-end times and clipboard restoration remain unmeasured.

## Medians of three trials per app

| Metric | Flutter release | Blood + Swift | Swift-free Native |
|---|---:|---:|---:|
| Recording file first seen after shortcut | 149 ms | 66 ms | 116 ms |
| Stop to worker exit | 2,350 ms | 2,800 ms | 760 ms |
| Stop to external edit | unavailable | unavailable | 798 ms |
| First shortcut to external edit | unavailable | unavailable | 5,355 ms |
| Edit to clipboard restored | unavailable | unavailable | 234 ms |
| Exact phrase, single paste and restoration | 0/3 | 0/3 | 3/3 |
| Pre-trigger process tree RSS | 100.5 MiB | 108.1 MiB | 70.3 MiB |
| App peak RSS | 103.5 MiB | 109.1 MiB | 76.6 MiB |
| Worker peak RSS | 1,183.8 MiB | 1,159.8 MiB | 1,173.8 MiB |
| Peak process tree RSS | 1,269.9 MiB | 1,255.0 MiB | 1,246.3 MiB |
| End process tree RSS | 89.3 MiB | 94.7 MiB | 74.3 MiB |

[Per-trial data and statistics](live-results.json) include all nine runs in the comparison. Missing events use -1. Stop to worker exit was 2,779 / 2,350 / 1,650 ms for Flutter, 2,960 / 2,800 / 1,630 ms for Blood + Swift, and 2,040 / 660 / 760 ms for Native. Native stop to edit took 2,113 / 688 / 798 ms. The earlier three uninterrupted Native trials before worker-exit tracking took 2,124 / 695 / 867 ms and passed the same insertion and restoration checks.

The worker dominated peak RSS. Native's median total peak was within 2% of both alternatives. Native finished its worker sooner in these runs. Sequential runs, caching, memory pressure and different app pipelines limit any speed claim. The first Native edit took over two seconds in each series. There is no measured three-way winner for external insertion.

## Procedure and limits

* The same Samantha speech fixture played through the laptop speakers into the built-in mic. Each release recorded its own acoustic take of “The blue bicycle is parked beside the garden gate.” Playback started 1.15 s after the first shortcut. Stop was sent around 4.55 s. No direct WAV injection, user speech test or volume adjustment. All apps used installed Parakeet v3 Q8_0 GGUF weights. No downloads or conversion.
* The [separate AppKit editor](tools/live/editor.m) posted system keyboard events with CGEventPost while its NSTextView had focus. Both Blood apps used temporary Control-Shift-Command-J toggles, with per-clip workers and clipboard restoration enabled. Flutter used its existing Option-Shift-Command-D raw toggle after simulated hold Option failed to produce a detectable recording. Raw bypasses optional processing. These tests exercise global event handling, not a physical keyboard or every binding.
* Native received one paste and one edit per trial, with no detected focus loss. Comparison ignored case and punctuation. The editor checked a nonempty clipboard in memory, compared every advertised type and its bytes for each item, and observed a change followed by restoration. Unchanged clipboard without paste counts as untested. Other editors, browser-specific typing, multiple clipboard items and clipboard races remain unverified.
* The app and descendants were sampled every ~10 ms via libproc. RSS includes shared pages and can miss brief spikes. Each peak is measured independently. The recording file is a proxy for startup. Worker disappearance includes dispatch and model load and cannot establish successful delivery. The editor timed its first actual text change, then waited 1.5 s, or 14 s after stop without a change. End samples therefore differ in observation time. Blood settings windows were open and Flutter was in the menu bar. Pre-trigger RSS is specific to these sessions. See [earlier idle measurements](RESULTS.md) for a different methodology.
* Exploratory attempts were excluded from the comparison. Native synthetic F18 and right Shift did not yield a confirmed paste. A J pilot pasted correctly but flagged focus loss. An interrupted Flutter raw pilot kept recording after losing focus. The test instance was quit and its 1,194,490-byte temporary file deleted without reading it. Subsequent trials monitored the correct project-local temp directory and added a stop guard. No test mic files remained there. No clipboard contents or transcripts appear in the metrics.

## Permission follow-up

System Settings showed all three Accessibility entries enabled. Native reported access. A fresh Blood + Swift process reported false, and Flutter's Test dictation screen showed Grant access. All three ad hoc signatures passed codesign verification. The cause of the discrepancy is unconfirmed. Refresh grants for the exact release bundles, relaunch and check each app before rerunning. Do not alter permissions automatically. Blood + Swift and Flutter both listen for Option by default, so isolate shortcut listeners during testing.

The [build script](tools/live/build.sh) builds only the disposable editor. Use dedicated test processes and verify the assigned shortcut and temp directory before running it. Use the generated AIFF from the command below. The editor expects app kind (native, hybrid or flutter), PID, trial number, absolute fixture path and absolute recording directory. Set AURA_RAW=1 for Flutter's raw shortcut. The editor can quit a target with an unfinished clip. Blood + Swift persists registered chords even from command-line overrides. The temporary entry was removed after this test and its absence checked. Collect the editor's stdout as one JSON file per run.

```sh
bash tools/live/build.sh
say -v Samantha -r 160 -o build/e2e/phrase.aiff 'The blue bicycle is parked beside the garden gate.'
python3 tools/live/report.py build/e2e/{matched-native,matched-flutter,hybrid}-[123].json
```
