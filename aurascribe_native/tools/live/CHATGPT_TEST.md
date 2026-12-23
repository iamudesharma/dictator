# ChatGPT desktop verification

Use only with permission to play synthetic speech through the microphone and insert it into an empty composer. The tester never sends a Return key. It checks that the composer is blank, watches the actual focused AX text area, and cleans up only a matching synthetic paste with its selection confirmed. Check for leftover text if the test fails. No clipboard contents, audio or transcript are included in JSON.

From the Native project directory, build the tester without changing the app signature.

```sh
mkdir -p build/e2e
clang -fobjc-arc -O2 -framework Cocoa -framework Carbon tools/live/chat.m -o build/e2e/chat
say -v Samantha -r 160 -o build/e2e/phrase.aiff 'The blue bicycle is parked beside the garden gate.'
```

Confirm that only the installed Native release is running, that Playground shows Accessibility ready, and that the microphone is authorized. Use Hold Option with clipboard restoration on and live typing off. Focus a blank ChatGPT desktop composer. Run this from an authorized test host, with the installed Native process ID as the first argument.

```sh
build/e2e/chat "$NATIVE_PID" "$PWD/build/e2e/phrase.aiff"
```

The tester synthesizes left Option down and up around a 4.55-second microphone session, samples Native and its descendants (excluding ChatGPT and the tester), and polls for an observed field change. RSS in MiB can double-count shared pages and miss short peaks. Timings include observation delay. Compare the observed transient paste with the field and verify all original clipboard items and bytes after restoration. A value of -1 means an event was missing. A clean pass requires the editor to be blank again. Phrase recognition accuracy is reported separately.
