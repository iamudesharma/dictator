# AuraScribe macOS port coverage

The comparison target is the parent [implementation ledger](../docs/implementation-checklist.md) and the current Flutter source. The local build uses Blood for AppKit control construction and decision logic. Swift and the parent macOS services still participate in runtime behavior. This is a test build with a separate bundle ID, defaults domain, Keychain service and storage area.

| Workflow | Blood entry points under core | Evidence and limits |
|---|---|---|
| Settings, status menu, first use | screens, tray, appkit, guide, dialog | Native navigation and modal smoke tests cover all 12 pages, the guide and cancelled test insertion. Layout and editors differ from Flutter. |
| Record, stop, cancel, raw mode, hotkeys | controller, session, input, keys, policy | State tests and in-memory action dispatch cover cancellation and release. Native key registration, microphone routing, output ducking and restoration need hardware testing. |
| Live and final delivery | live, delivery, policy, controller | Moonshine streaming fixture, WAV snapshot equivalence, queued paste, failed suffix recovery and revision tests. Live insertion commits stable words only. Profiles force final delivery. Grammar and replacement rules run on final delivery. |
| Clipboard, AX and recovery | guide, delivery, commands | The native services pin targets. A five-minute recovery buffer is separate from opt-in history. Test each target editor and permission state before relying on automatic insertion. |
| Models, idle cleanup, downloads and imports | catalog, models, releases, workflow | Moonshine, Parakeet v3 and Whisper tiny.en decoded local audio. Only Moonshine supports retained sessions. Other models use per-job workers. No full-catalog, pressure or interrupted-download run on this build. |
| Voice commands, vocabulary and profiles | commands, pipeline, output, workflow | Text rules, number formatting, scoped ordering, import and reply cleanup have automated coverage. Model-generated text quality and selection replacement still need real-editor trials. Profiles and commands use text editors. |
| Preferences and history | foundation, import, policy | Synthetic migration includes keyboard assignments, vocabulary, profiles and commands. Import is selective. Configure shortcuts, secrets, permissions, memory, retention and updates separately. History caps at 100 entries. |
| Meetings and summaries | jobs, meeting | Two WAV tracks with a simulated start offset verify ordering, title, versioning and partial file output. A fake summarizer checks bounded UTF-8 reduction. Actual screen capture, echo cancellation, speaker models and Gemma summaries need separate validation. |
| Filter and virtual microphone | jobs, screens | The device, preview and installer controls call native services. No driver was installed. Routing and monitoring remain unverified. |
| Screenshots and notes | jobs, accessories, dialog | Capture, OCR, saved annotations, dictation into notes and export use Vision and AppKit. Screen permissions and end-to-end editing remain unverified. |
| Updates | jobs, releases | Tests cover asset selection, cancellation and simulated idle routing. A signed newer release is necessary for replacement testing. |
| Benchmarks and diagnostics | controller, screens, workflow | Compare script measures idle footprint and separate worker RSS. WAV reports from the UI measure the host process only. The Playground exposes pipeline checks and diagnostic export. |

## Remaining implementation boundaries

- AppKit, Accessibility, Carbon shortcuts, Keychain, CoreAudio, AVFoundation, ScreenCaptureKit, Vision, native drawing, code-signing checks and device callbacks use macOS adapters.
- Swift also manages process launch and lifetimes, asynchronous completions, URLSession transfers, filesystem transactions, JSON decoding, history persistence and some status and error handling. A stricter Blood-only logic port still needs work here.
- The build consumes native libraries staged from the Flutter release, the parent transcribe helper and generated adapters from parent Swift sources. The app executable runs without Flutter or Dart. The disk image is tied to this checkout.
- The Blood defaults use Parakeet v3 and final delivery. Flutter starts with Whisper and live typing when no preferences exist. Match the model, delivery mode and retention settings before comparing an interactive session.

See [results](RESULTS.md) for the measured release and [instructions](README.md) for local testing.
