# Native 0.2.1 in the ChatGPT desktop composer

On 23 December 2026 the clean install in Applications passed five external insertions. The user also reported dictating a message with the physical Option key. The automated test simulated left Option and played a nine-word speech fixture through speakers into the microphone. It used the installed Parakeet v3 Q8_0 weights. The editor stayed focused. Test text was cleared, no test message was submitted, and no recording remained in Native’s temporary directory.

## Results

Each inserted string matched the observed clipboard text after trimming outer newlines. The previous clipboard contained one item. All its advertised types and bytes matched after every trial. Two initial trials with normal silence detection ended inference before the simulated key release. Their release-based timings are excluded. The following three trials used a temporary launch override disabling silence detection. The app was then restarted with normal preferences and confirmed microphone and Accessibility access.

| Measurement | First | Second | Third | Median |
|---|---:|---:|---:|---:|
| Option release to worker exit, ms | 1494 | 532 | 738 | 738 |
| Option release to observed ChatGPT edit, ms | 1717 | 678 | 806 | 806 |
| Edit to original clipboard restored, ms | 123 | 195 | 207 | 195 |
| Native peak RSS, MiB | 114.0 | 93.7 | 52.9 | 93.7 |
| Native plus worker peak RSS, MiB | 1231.3 | 1235.1 | 1179.5 | 1231.3 |
| RSS one second after worker exit, MiB | 100.5 | 50.7 | 50.0 | 50.7 |

One of three timed trials and neither pilot reproduced every word of the synthetic phrase, ignoring punctuation and case. This is an acoustic playback check, not a speech accuracy benchmark. The app delivered what it transcribed in all five. Timing includes Accessibility observation delay. RSS excludes ChatGPT and the measurement process, can count shared pages twice, and may miss brief peaks. The three trials are too few to estimate tail latency.

[Per-trial metrics](chatgpt-live.json) · [Test procedure](tools/live/CHATGPT_TEST.md) · [Earlier investigation](CHATGPT.md)

The older application bundles were removed after verified ZIP backups. Only /Applications/AuraScribe Native.app remains installed. The repository source, settings and existing weights were preserved. The previous permission issue was resolved after a clean install, a reset of Native’s Accessibility entry and a fresh user grant. The separate contribution of each change is unknown.
