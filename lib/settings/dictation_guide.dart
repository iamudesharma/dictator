import 'package:material_ui/material_ui.dart';

/// Runs permission checks on demand. The practice phrase goes through the user's
/// regular global shortcut and external editor.
class DictationGuide extends StatefulWidget {
  const DictationGuide(
      {super.key,
      required this.microphone,
      required this.accessibility,
      required this.requestAccessibility,
      required this.loadModel,
      required this.model,
      required this.loaded,
      required this.shortcut,
      required this.pasteShortcut,
      required this.result,
      required this.sent,
      required this.openSettings,
      required this.busy});
  final Future<bool> Function(bool request) microphone;
  final Future<bool> Function() accessibility;
  final Future<void> Function() requestAccessibility;
  final Future<String?> Function() loadModel;
  final String model, shortcut, pasteShortcut;
  final bool loaded, busy, sent;
  final String? result;
  final VoidCallback openSettings;
  @override
  State<DictationGuide> createState() => _DictationGuideState();
}

class _DictationGuideState extends State<DictationGuide> {
  bool? mic, ax;
  bool checking = false;
  String? error, confirmation;
  @override
  void initState() {
    super.initState();
    _check();
  }

  @override
  void didUpdateWidget(DictationGuide oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.result != widget.result) confirmation = null;
  }

  Future<void> _check(
      {bool requestMic = false,
      bool requestAx = false,
      bool load = false}) async {
    if (checking) return;
    setState(() {
      checking = true;
      error = null;
    });
    try {
      if (requestAx) await widget.requestAccessibility();
      ax = await widget.accessibility();
      mic = await widget.microphone(requestMic);
      if (load) error = await widget.loadModel();
    } catch (e) {
      error = e.toString();
    } finally {
      if (mounted) setState(() => checking = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final enabled = !checking && !widget.busy;
    return ListView(padding: const EdgeInsets.all(32), children: [
      Text('Test dictation', style: Theme.of(context).textTheme.headlineMedium),
      ListTile(
          title: const Text('Microphone'),
          subtitle: Text(mic == true
              ? 'Input available'
              : 'Check permission and the selected input'),
          trailing: TextButton(
              onPressed: enabled ? () => _check(requestMic: true) : null,
              child: const Text('Check input'))),
      ListTile(
          title: const Text('Accessibility'),
          subtitle:
              Text(ax == true ? 'Allowed' : 'Allow insertion into other apps'),
          trailing: TextButton(
              onPressed: enabled ? () => _check(requestAx: ax == false) : null,
              child: Text(ax == false ? 'Grant access' : 'Recheck'))),
      ListTile(
          title: Text(widget.model),
          subtitle: Text(widget.loaded
              ? 'Model ready'
              : 'Load the selected model to verify it. Missing files require a download.'),
          trailing: TextButton(
              onPressed:
                  enabled && !widget.loaded ? () => _check(load: true) : null,
              child: const Text('Download & load'))),
      if (error != null) Text(error!),
      const Divider(),
      Text('Try your own text field',
          style: Theme.of(context).textTheme.titleLarge),
      Text(
          'Click an empty field in TextEdit or your browser. Say “twenty five percent” using your shortcut. ${widget.shortcut}. Return here after processing.'),
      if (widget.result != null) Text(widget.result!),
      if (widget.sent)
        Wrap(children: [
          TextButton(
              onPressed: () =>
                  setState(() => confirmation = 'Confirmed in your editor.'),
              child: const Text('Text appeared')),
          TextButton(
              onPressed: () => setState(() => confirmation =
                  'Click the intended field and use ${widget.pasteShortcut} for Paste last dictation within five minutes.'),
              child: const Text('Field stayed empty')),
        ]),
      if (confirmation != null) Text(confirmation!),
      Align(
          alignment: Alignment.centerLeft,
          child: TextButton(
              onPressed: widget.openSettings,
              child: const Text('Open settings'))),
    ]);
  }
}
