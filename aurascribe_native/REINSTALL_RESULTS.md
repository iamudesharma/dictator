# AuraScribe after reinstall • 23 December 2026

The Flutter app in Applications had the same version number as the checkout's release (1.0.0) and a different ad hoc code signature. The installed copy was archived, verified, removed and replaced with the checkout release. Blood + Swift 0.1.0 was installed in Applications from its verified bundle. Source builds and project weights were retained. The previous Flutter installation is kept only as a rollback ZIP in build/e2e. No app was re-signed.

| App | Code directory hash |
|---|---|
| Superseded Flutter | 083753190636813204d88a63ce474a6f52097bd2 |
| Installed Flutter | c2895b36a492a1ddfe8541de713c456bc89d770d |
| Installed Blood + Swift | 6ffb1478d7b1ab750d0d452e769d8cce87630e96 |

## Live comparison

Medians of three sequential trials per app on the same Mac. [Per-trial JSON](reinstall-results.json) includes event counts and timing ranges. RSS measures resident pages sampled every ~10 ms, with possible shared-page double counting and missed peaks. App and worker maxima can occur at different times.

| Metric | Native | Blood + Swift | Flutter |
|---|---:|---:|---:|
| Full passes | 3/3 | 0/3 | 0/3 |
| First recording file | 123 ms | 62 ms | 149 ms |
| Stop to worker exit | 2040 ms | 1849 ms | 2110 ms |
| Stop to editor change | 2080 ms | Unavailable | Unavailable |
| Start to editor change | 6634 ms | Unavailable | Unavailable |
| Editor change to clipboard restore | 234 ms | Unavailable | Unavailable |
| Before shortcut | 53.8 MiB | 91 MiB | 97.3 MiB |
| App peak | 58.1 MiB | 93.5 MiB | 100.6 MiB |
| Worker peak | 1151.9 MiB | 1172.5 MiB | 1146.7 MiB |
| Peak including workers | 1226.4 MiB | 1254.4 MiB | 1236.7 MiB |
| One second after worker exit | 54.5 MiB | 83.6 MiB | 87.5 MiB |

Native inserted the nine-word phrase once in each trial with clipboard restoration and no detected focus loss. Stop to first edit took 2,993 / 2,080 / 963 ms. Restoration followed 200 / 234 / 246 ms later. The first measured worker took 2.909 s on Native, 9.720 s on Blood + Swift and 10.280 s on Flutter. Later runs varied substantially. Neither this sample nor the earlier Native median of 798 ms supports a stable end-to-end speed ranking across apps. Native had a smaller post-worker RSS in these sessions. The peak RSS of all three was close because of the model worker.

System Settings listed all three switches as enabled. The installed Flutter guide displayed Grant access and the installed Blood + Swift process returned false for Accessibility, including after relaunch. Neither produced any clipboard change or editor text during its measured trials. The underlying cause remains unconfirmed. The permission grants for the two exact Applications bundles need user review before external latency can be compared.

Three additional interrupted Flutter attempts were excluded. The stop guard quit the app and all three short temporary clips were removed without reading them. The tester now waits for recording file creation and delays playback on slow starts. All nine measured clips appeared in under 250 ms, so none needed that delay. All nine stayed focused and met the same timing conditions. No test recordings remained in the three recording directories. Temporary bindings were removed and both older apps quit to avoid competing Option listeners.

## What the editor measured

The same [external editor](tools/live/editor.m) and speaker-to-microphone phrase as the [previous run](LIVE_RESULTS.md) were used. Each trial observed recording file creation and audio playback, with the stop shortcut about 4.55 seconds after start. The fixture was replayed acoustically, so the microphone waveforms can vary. The software posted global keyboard events. The two Blood builds used Control-Shift-Command-J. Flutter used its built-in Option-Shift-Command-D raw toggle, bypassing optional formatting. Only one test listener used the target shortcut at a time. Native's original practice instance had shortcuts disabled and was excluded from process-tree measurements.

All three used the existing Parakeet v3 Q8_0 GGUF. Worker exit includes process startup and loading. It does not establish text insertion. The editor timed its first text change, counted actual paste events and compared normalized words. It required an observed clipboard change followed by byte equality across every type of every original item. The clipboard held one item. An unchanged clipboard alone cannot demonstrate restoration. No captured text or clipboard contents were logged. The editor waited up to 14 seconds after stop for a paste. Missing events have a value of -1 in the JSON. The one-second post-worker sample is the comparable recovery measurement. The final sample depends on whether the paste occurred.
