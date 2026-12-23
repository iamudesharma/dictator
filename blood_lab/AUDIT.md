# Swift dependency audit

Scope is the current [hybrid source](../aurascribe_blood/native), including source generated into its ignored build directory by [adapt.py](../aurascribe_blood/tools/adapt.py) and the parent files linked in [build.sh](../aurascribe_blood/build.sh). This is a proposed ownership split. It does not mark any stable component as replaced.

| Swift file | Transfer to Blood | Smallest proposed platform boundary |
|---|---|---|
| main.swift | CLI selection, model checks, launch order, fixture and benchmark commands | Autorelease pool and NSApplication entry via direct runtime calls |
| App.swift | State, preference snapshot, setup order, shortcut and modifier routing, status, feedback, local vs external target, timers, VAD, partial/final scheduling, cancellation generations, recovery expiry, lease accounting, shutdown | Main run loop, delegate trampolines, Timer or dispatch, sound, device and permission events. Use immutable job IDs across queues. |
| Bridge.swift | Control state, page selection, editor drafts, command routing, input validation and delayed insertion tests | Typed ObjC receivers, content view lifetimes, window/text delegate methods, native dialogs |
| Interface.swift | Model menu inventory, enabled states, settings mutations, choice lists, notes editing workflow, benchmark eligibility, login preferences | NSMenu callbacks, panels, workspace reveal, native editor selection, ServiceManagement |
| Audio.swift | Device ID preference and fallback, conversion policy, level normalization, format and sample counters | CoreAudio discovery and callbacks. Keep format negotiation, device teardown and sample handoff off the UI thread. |
| Practice.swift | Fixture path, local-only routing and results, self-test sequencing | NSTextView insert/selection and first responder |
| Typing.swift | Per-session dictionaries, acknowledgement order, stale result rejection, revision handling, suffix recovery | Pinned AX insert completion and local NSTextView dispatch |
| Pipeline.swift | Compile/validate plans, execute stages, fallback/error policy, preview and cancellation | Direct engine calls or framed worker requests. Replace returned NSString ownership arrays with explicit owned result buffers. |
| Preferences.swift | Preference decoding and migration, keyboard model overrides, shortcut conflicts and rollback | NSUserDefaults, input sources, Carbon register/unregister, callbacks. Persist only after successful registration. |
| Models.swift | Storage paths, catalog metadata, import checks, download/resume state, routing, decode jobs, prompt construction, stream finalization, error translation | Filesystem, verified digest API, URLSession transport, POSIX process control, engine C ABI. Keep GGML variants in separate address spaces. |
| Weights.swift | Availability, manifest decoding, download queue, credential UI decisions, cancellation, post-download selection | Keychain and download effects. Keep tokens out of worker arguments, URLs, diagnostics and imported defaults. |
| Warm.swift | Worker state, operation count, generations, idle deadline, pressure and eviction policy, preload and request protocol | Spawn/pipe/wait, process termination and OS memory pressure source |
| Meeting.swift | Track metadata, timeline, segment mapping, preserving old notes, publish and summary policy | PCM readers, resampling, atomic storage and optional diarization/LLM engine calls |
| Storage.swift | Retention, history representation, import/export, benchmark records and manual cleanup rules | Trash and open/save panels, file identity checks, Mach task counters and resource usage |
| Tools.swift | Meeting lifecycle, OCR sequencing, notes regeneration, filter state, installer choice, diagnostic redaction, command transformations, stale selection guards | ScreenCaptureKit, Vision, audio devices, AX range and current editor identity, signed installer dispatch |
| Annotation.swift | Stroke list, undo, coordinate transforms, document schema and export policy | NSView draw and mouse events, CoreGraphics and ImageIO encode. Preserve source image and sidecars. |
| Updates.swift | Release JSON, check cadence, manual/automatic branches, version/digest policy and user messages | Ephemeral URLSession, digest verification, file staging and workspace actions |
| Service.swift | Replace dynamic request/result dictionaries with typed events and explicit failure enums | No inherent native dependency once call sites move |
| Smoke.swift | Dialog scripts, synthetic session scenarios and assertions | Run-loop test harness and AppKit event injection into the test app only |

## Indirect dependencies

| Source compiled into the hybrid app | Blood responsibility | Effect requiring framework access |
|---|---|---|
| AccessibilityPlugin.swift and HotkeyPlugin | Guard target identity, choose paste strategy, clipboard restoration, terminal/Chromium exceptions, keyboard source mapping, taps/holds, volume restore rules, login and consent state | AXUIElement, CGEvent, NSPasteboard, Carbon input sources, event taps, CoreAudio device IDs, Security and ServiceManagement. Private clipboard success does not prove rich clipboard restoration. |
| DictationIndicatorPanel.swift and TextInsertionPolicy.swift | Phase, placement, meter and per-editor policy | Nonactivating NSPanel, drawing, screen coordinates, focus-preserving show/hide |
| CapturePlugin.swift | Consent, recording limits, track names/timestamps, retention, OCR and error policy | ScreenCaptureKit delegates, AVAudioEngine, CoreMedia, Vision blocks, screen permission and file URLs |
| VoiceFilterPlugin.swift | Gain/gate policy, preview consent, routing state, installer eligibility | Voice-processing IO, real-time sample path, HAL device interface and signed external installer |
| UpdatePlugin.swift | Candidate selection, idle gate, rollback plan and reporting | Security.framework signature/team checks, Gatekeeper, disk mount, replacement and relaunch helper |

**Native requirement.** No Swift-only public entry point was identified in this inventory. A Swift-free adapter can use C, Objective-C or Objective-C++ where available. This remains a design assessment for the untested frameworks. Keep the existing Swift services in the working app until each replacement passes behavioral tests. The C++ recognition, Gemma, transcribe and virtual device binaries are independent of the Swift host. Replacing them is a separate decision.

**State contract.** The main queue owns UI and accepts only events tagged with the current session and generation. A single serial owner per model tracks uninitialized, loading, leased, idle and retiring states. Increment leases before opening capture or queuing decode. Release after the final acknowledgement or cancellation fence. Pressure, model changes and idle timers retire only an unleased generation. Stop accepting PCM before draining callbacks and disposing buffers. Late callbacks discard output and free resources. Crash recovery must never replay an external paste or a stale selection replacement.
