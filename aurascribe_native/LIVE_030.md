# Native 0.2.2 and 0.3.0 on this Mac

The installed app is 0.3.0. The previous executable is archived in build/live030/Native-022.bundle alongside its workers. The previous app is archived outside Applications.

## ChatGPT desktop

The tester uses a blank composer, synthesized Option key events, microphone input and a fixed synthetic voice phrase. It polls the focused field, checks the temporary clipboard paste and compares clipboard types and bytes after restoration. No chat message is submitted. Automatic silence cutoff is temporarily disabled. Combined RSS includes sampled child processes, can miss short peaks and may count shared pages more than once. Medians cover verified insertions with clipboard restoration, including recognition errors. Cleanup is measured separately. A dash means no valid measurement.

| Metric | 0.2.2 | 0.3.0 |
| --- | ---: | ---: |
| Option release to visible text (ms) | 403 | 1602 |
| Option down to detected audio file (ms) | 80 | 89 |
| Text visible to clipboard restored (ms) | 218 | 131 |
| Peak process tree RSS (MiB) | 988.5 | 916 |
| Worker peak RSS (MiB) | 930.1 | 863.3 |
| App peak RSS (MiB) | 70.3 | 56.4 |
| Before shortcut RSS (MiB) | 68.7 | 48.8 |
| One second after worker exit RSS (MiB) | 56.5 | 53.8 |

0.2.2 had 5 successful insertions, 5 exact phrases after normalization and release-to-field times of 1792, 409, 403, 379, 388 ms.

0.3.0 had 3 successful insertions, 1 exact phrases after normalization and release-to-field times of 1887, 492, no insertion, 1602 ms.

### Interpretation

Native 0.2.2 inserted the expected phrase in all five attempts. Native 0.3.0 inserted text matching its temporary paste in three of four attempts. Only one matched the expected words. All three pastes restored the original clipboard. In trial three the worker exited 1,922 ms after release, focus stayed put and neither the clipboard nor the field changed within 18 seconds. The cause is unresolved. The helper cleared five exact test phrases on 0.2.2 and one on 0.3.0. It left unrecognized text alone. A fifth trial was blocked before recording because ChatGPT still exposed nonempty fields.

The live medians favor 0.2.2 for latency. Including the missing insertion, median peak tree RSS was 931.0 MiB on 0.3.0. The two versions ran sequentially on this Mac. The speaker-to-microphone path, background load, pauses between trials and file caching were uncontrolled. The first two 0.3.0 attempts from a separate launch were excluded as a pair because Native restarted mid-series. The fixed-file results below give no evidence of a comparable inference regression.

## Capture checks on 0.3.0

One measured run per action through the installed app’s settings buttons. Baseline and peak are sampled process tree RSS in MiB. Capture cards, automatic screenshot copying, history and opening were disabled for the tests. Video microphone and system audio were off. No matched 0.2.2 capture measurements are available.

| Action | Observed ms | Baseline | Peak | Verification |
| --- | ---: | ---: | ---: | --- |
| Display | 320 | 56.0 | 67.0 | 2880 × 1800 PNG |
| Dragged area | 126 | 58.2 | 107.4 | 1196 × 316 PNG |
| Copy text | 375 | 68.1 | 113.4 | BLUE GARDEN 4729 |
| Stop video | 176 | 85.3 | 92.7 | 3.778 s H.264, 1728 × 1080, 111 distinct decoded frames, no audio |

Times run from display button press, mouse release or stop button press to observation of the file, clipboard change or MP4 metadata respectively. Polling and automation add overhead. Tesseract confirmed the token in both images. Native OCR produced the exact token and the harness restored the original clipboard. Screenshots and movie left it unchanged. An earlier temporary display shortcut produced no file and the clipboard changed during that attempt. Its cause and restoration could not be verified. The separate Vision verification helper stalled on an initial PNG, which Tesseract verified independently. Capture shortcut operation remains unverified.

Only Native’s microphone, Accessibility and screen recording grants were reset. After testing the installed app was restarted without the temporary preference overrides. It reported microphone and Accessibility ready with Hold Option configured.

## Identical input comparison

Fresh isolated Parakeet v3 workers, same Q8_0 weights, one-second loading head start and alternating order. This measures finalized input to worker exit. File cache and other activity can affect results. RSS comes from wait4 and includes mapped pages. The seven pairs produced identical outputs, including empty responses to noise and silence.

| Fixture | 0.2.2 ms | 0.3.0 ms | 0.2.2 MiB | 0.3.0 MiB |
| --- | ---: | ---: | ---: | ---: |
| fixture.wav | 1811 | 441 | 823.75 | 876.36 |
| phrase.wav | 229 | 236 | 860.7 | 860.59 |
| jobs-silence.wav | 346 | 323 | 818.33 | 871.81 |
| fleurs-en.wav | 604 | 609 | 897.58 | 873.67 |
| jfk.wav | 621 | 652 | 875.73 | 899.86 |
| noise.wav | 821 | 1028 | 918.31 | 833.31 |
| multitalker-2spk-mix.wav | 777 | 751 | 914.97 | 911.53 |
| Median | 621 | 609 | 875.73 | 873.67 |

The first worker pair had an unusually long 0.2.2 run. The small median difference does not establish a consistent speedup. See [raw measurements](live-030.json).
