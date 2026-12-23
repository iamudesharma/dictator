"""Render evidence from the actual logs. Call after verification and comparison."""
from pathlib import Path
import json
import subprocess
import sys

def results(filename):
    return subprocess.check_output([sys.executable,'tools/results.py',filename],text=True)

def load(path):
    return json.loads(Path(path).read_text())

fixture = load('measurements.json')['hashes']
assert all(load(name)['hashes']==fixture for name in ['first-run.json','second-run.json'])
assert all(load(name)['runs']!=load('measurements.json')['runs'] for name in ['first-run.json','second-run.json'])
stream=load('stream.json')
editor=load('practice.json')
assert stream['exact'] and stream['callbackCancelled']
log=Path('build/verify.log').read_text()
assert 'All practice transcripts delivered' in log and 'passed=31 failed=0' in log
print("""# Native verification results

AuraScribe Native 0.2.0 was compared with the installed Flutter release and Blood + Swift build on the same Apple silicon Mac. The [0.1.0 measurements](v0.1.0.json) and two earlier development runs are retained for reference. The interactive Native practice instance stayed open during comparison. Each idle sample measures only its new instance and children.

## Final build

Values are medians with observed minimum and maximum in parentheses. Each application had three launches and three fresh worker processes per measured model. Launch order rotated across rounds. A fresh process can still benefit from the OS file cache.
""")
print(results('measurements.json'))
print("""[Raw final results](measurements.json) include the WAV and model hashes. [Comparison driver](tools/compare.py) and [checks](tools/results.py) are included.

* Idle uses an eight-second sample of newly launched menu apps through the project's measure_memory.py. The native and hybrid apps use --measure with hidden settings. Native skips startup work such as shortcuts, preload and update checks in measurement mode. Flutter uses its release launcher. There were no resident worker children at sample time. A physical footprint is different from RSS.
* Cold latency is elapsed launch-through-exit of the **standalone worker**, measured with a monotonic clock around /usr/bin/time -l. Peak RSS comes from that child's maximum resident set. The same 106,000-sample 16 kHz mono WAV (6.625 seconds) went to each worker. No live capture, microphone setup, UI, grammar, paste or other postprocessing was timed here. Transcript equality trims only leading and trailing whitespace. No ground-truth word error rate was measured.
* Moonshine uses the same tiny INT8 ONNX files and tokens with Sherpa. The Flutter release uses the bundled Dart AOT worker, the hybrid its C++ worker, and Native the Blood Sherpa worker. Parakeet uses the same v3 Q8_0 GGUF, CPU, two threads, English and a 2048 context. The other apps use their transcribe binaries. Native uses the linked transcribe.cpp C API. No weights were converted or downloaded.
* Differences between the two Blood builds are small relative to cold-run variation. The first session had slower Native medians for both models, the second had faster Native medians. The repeated idle footprint reduction versus Flutter is the clearest result. There is no reliable general latency win or consistent reduction in Parakeet peak memory. Three runs cannot establish tail latency or prove sustained behavior.

## Native editor and streaming

The [editor test](tools/practice.py) exercised actual UI delivery. Each estimate covers one local sample action through the next 100 ms completion poll. Process-tree RSS sums the app and its descendants sampled with ps about every 50 ms plus command overhead. Summing RSS can double-count shared pages and sampling can miss spikes. These readings have no equivalent Flutter or hybrid UI run.

| Private editor | Approximate ms | Sampled tree peak MiB | Samples |
|---|---:|---:|---:|""")
for key,row in editor.items():
    print(f"| {key} | {row['approxMs']} | {row['sampledTreePeakMiB']} | {row['samples']} |")
print(f"""
[Streaming test](tools/stream.py) paced 100 ms blocks of the same WAV. The first Moonshine rolling partial appeared by {stream['firstObservedPartialMs']} ms. Stop to final took {stream['stopToFinalMs']} ms. The final output equaled the batch output. Parakeet returned the expected cancellation status through the Blood abort callback. A separate Moonshine streaming worker exited {stream['terminateMs']} ms after termination was requested. These are single observations. [Streaming data](stream.json) and [editor samples](practice.json).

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
{log.strip()}
```

## Prior comparison sessions

[First record](first-run.json)

{results('first-run.json')}
[Second record](second-run.json)

{results('second-run.json')}""")
