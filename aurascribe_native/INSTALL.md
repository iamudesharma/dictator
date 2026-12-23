# AuraScribe Native 0.3.4 preview

For Apple silicon Macs running macOS 15.5 or later. This test build is ad hoc signed and has no Apple notarization. Gatekeeper may block it. Verify the disk image against the published SHA-256 checksum before opening it.

1. Copy **AuraScribe Native.app** to Applications. Quit other dictation apps using the same shortcut.
2. Use an existing AuraScribe project or prepare an empty workspace with `mkdir -p "$HOME/AuraScribe/.aurascribe/models"`. Launch the app. If it asks for storage, use **Choose project…** and select the outer **AuraScribe** folder. Keep that folder writable and available.
3. Open **Settings → Speech models → Browse all models**. Choose a model such as Cohere Transcribe 2 Nano. The image includes no model weights. Matching local weights can be reused. Review the selected model's terms before downloading.
4. Grant microphone access for dictation and Accessibility for insertion into other apps. A new local signature can require fresh grants. Choose **Hold Option** under **General**. Try the Playground first, then hold Option in a blank editor, speak and release.
5. If speech ends early, turn off **Stop after silence** under **General**. Use **Text tools** to configure English filler removal and autocorrection.

This preview runs separately from Flutter. It omits Gemma, Nemotron and the optional virtual microphone installer. Screen capture needs its own permission. Optional OpenCode features may transmit text to a configured provider. See the [source and test reports](https://github.com/iamudesharma/dictator/tree/native-v0.3.4/aurascribe_native).
