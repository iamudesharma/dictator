# AuraScribe Native 0.3.3 dictation

Native uses the existing project model directory. Cohere Transcribe 2 Nano Q8_0 (527,797,280 bytes) is selected for this installation. The 0.3.2 rollback bundle is in `build/live033/Native-032.bundle`. Both app versions share Native preferences.

## Text tools

Settings → Text tools controls English hesitation removal and conservative autocorrection, both enabled by default. Correction uses local spelling and contraction rules with sentence capitalization. Explicit app profiles and vocabulary run afterward. Raw dictation bypasses cleanup. A filler-only result should produce no paste. Repeated word removal, spoken symbols, spoken formatting, spacing, silence compaction, return to app, browser pause, speaker-only ducking, live preview and copy-only delivery are configurable. Browser automation can require an additional macOS grant.

Blood 0.0.19 passed check, lint and 43 tests (40 cached on the final build). The isolated macOS suite exercised 14 settings pages, English cleanup, filler-only suppression, app formatting precedence, raw and German bypasses, and pasteboard guards. The direct Nano CLI returned both hesitations from “Um, the blue bicycle, uh, is parked beside the garden gate.” The isolated correction fixture also included “teh” and “dont”. Browser media control and optional audio routes require separate live validation.

## Live method

A synthesized spoken sentence plays through speakers into the Mac microphone during a generated global Option hold of about 4.55 seconds. The harness checks a blank ChatGPT desktop composer, samples the app and worker RSS, observes the first nonempty Accessibility value after release, compares it with the temporary paste, and checks clipboard types and bytes after restoration. Word matching ignores case and punctuation. No message is submitted. Peak RSS is sampled combined resident memory, which can count shared pages twice. Three runs per version include the first load and are too few to establish a sustained speed or memory change.

Initial 0.3.2 attempts with unbalanced playback and automatic silence stop gave one missing insertion, one partial insertion at 903 ms and one early stop before release. Clipboard contents matched afterward in all three. The controlled comparison uses the same level-balanced WAV and a temporary launch override disabling automatic silence stop on both versions.

## Results

Both builds used byte-identical transcribe-hex executables. The installed 0.3.3 process reported microphone and Accessibility access after relaunch.

| Metric | 0.3.2 | 0.3.3 |
|---|---:|---:|
| Release to first text, in order (ms) | 2228, 578, 526 | 1120, 526, 514 |
| Median release to first text (ms) | 578 | 526 |
| Median insertion to clipboard restoration (ms) | 219 | 217 |
| Median idle RSS (MiB) | 85.7 | 87.6 |
| Median app peak RSS (MiB) | 89.9 | 90.3 |
| Median worker peak RSS (MiB) | 644.5 | 644.9 |
| Median combined peak RSS (MiB) | 700.7 | 735.3 |
| Expected words and restored clipboard | 3/3 | 3/3 |

Combined peak is the maximum simultaneous sample per run. Component medians need not add up. Release to text fell by 52 ms (9%). Combined peak rose by 34.6 MiB (4.9%). The limited sample does not isolate an overhead from the text tools or demonstrate a persistent speedup.

### Additional 0.3.3 checks

With automatic stop disabled, the filler phrase yielded the expected words with neither hesitation, 729 ms to insertion and 720.1 MiB peak. The raw CLI comparison uses the source WAV, so the microphone pass cannot isolate which processing stage removed the hesitations.

After relaunch with normal settings, Stop after silence was enabled. Two attempts produced contiguous fragments of the sentence, at 750 ms and 549 ms respectively. The second shortened the initial wait from 1.15 s to 0.65 s and the hold from 4.55 s to 3.85 s. In both runs the worker was already using memory during the hold, consistent with early finalization. The composer matched the paste and the original clipboard was restored in both. The exact trigger needs further investigation. For reliable manual release with this fixture, disable Stop after silence in General. No persistent change was made to this preference.

All six 0.3.3 trials restored the original clipboard and removed only the recognized test text. See [measurements](live-033.json) for individual samples.
