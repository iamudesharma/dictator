# AuraScribe Native 0.3.2 model update

The [Hex definitions](https://github.com/anomalyco/hex/blob/8c6fd7d8a8018721ef998de0ed7ef4aa3e610138/src/transcription/definitions.rs) and [artifact pins](https://github.com/anomalyco/hex/blob/8c6fd7d8a8018721ef998de0ed7ef4aa3e610138/src/transcription/artifacts.rs) were checked against the Native 0.3.1 catalog. The [Flutter update](https://github.com/iamudesharma/dictator/pull/4) also includes Orukeet and Granite. Native keeps their Flutter storage IDs. Existing entries, including the original Cohere, remain in place. Native excludes Gemma and Nemotron.

Use **Settings → Speech models → Browse all models**. The arrow shows missing bytes rounded up to decimal MB. The downloader checks the pinned revision, byte count and SHA-256 before activation. The original language options now also include the remaining Cohere languages.

| Added model | Download | Runtime architecture |
|---|---:|---|
| [Orukeet](https://huggingface.co/handy-computer/orukeet-gguf/tree/c5511a3850fce1cbbfa5d94ef815966e1d99275f) | 740 MB | `parakeet` |
| [Fluid Speech Pro](https://huggingface.co/TalkMate/fluid-speech-pro-gguf/tree/d59dc79f7e04715c5b0ba07f01106f71ebea97dc) | 742 MB | `parakeet` |
| [Qwen3-ASR 1.7B](https://huggingface.co/handy-computer/Qwen3-ASR-1.7B-gguf/tree/0e0a596e3959c3f3f2ab7d443a5b6f0f4a4bba6f) | 2,186 MB | `qwen3_asr` |
| [Cohere Transcribe 2](https://huggingface.co/handy-computer/cohere-transcribe-2.0-gguf/tree/c5ee570b152bafdede71a08da15a10526d889209) | 2,353 MB | `cohere_v2` |
| [Cohere Transcribe 2 Nano](https://huggingface.co/handy-computer/cohere-transcribe-2.0-nano-gguf/tree/e964315c3683c5c767418452ccce0819f455ac11) | 528 MB | `cohere_v2` |
| [KB-Whisper Medium](https://huggingface.co/KBLab/kb-whisper-medium/tree/0abe10b9d7f75d0902656e5c06c5c4d549604dc5) | 540 MB | `whisper` |
| [Granite Speech 5.0](https://huggingface.co/17slever17/granite-speech-5.0-470m-turboctc-multilingual-GGUF/tree/62f64d9d5ad35989b06caf199cafe7155944a22b) | 506 MB | `granite_speech5_ctc` |

Apple Speech uses the system framework and requires on-device language support. Only selecting the option requests Speech Recognition permission. Auto uses the current system locale.

## What was checked

- All seven Hugging Face file endpoints returned HTTP 302 with the expected linked size and digest. No new model payload was fetched.
- The isolated AppKit run checked identifiers, enabled selection actions, download markers, decoder routes, 13 settings pages and fixture recognition with the three installed models. All 39 Blood tests passed.
- A separate CPU run of the new CLI using the existing Parakeet v3 weights returned the expected blue bicycle sentence. Native’s existing optimized Parakeet path remains in place.
- The installed 0.3.2 process reported microphone and Accessibility access after restart. Parakeet v3 remained selected.
- No speech accuracy, latency or memory claims are made for the new models. Their weights were not loaded. Apple Speech recognition was not authorized or run. Screen recording was not retested.

The local [0.3.1 rollback bundle](build/live032/Native-031.bundle) is archived outside Applications. The [0.3.2 smoke test log](build/models-smoke.log) contains the AppKit assertions.
