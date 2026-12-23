import 'package:material_ui/material_ui.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:voice_to_text/settings/dictation_guide.dart';

void main() {
  testWidgets(
      'checks silently, requests permission on click, and explains missed delivery',
      (tester) async {
    final requests = <bool>[];
    var loads = 0;
    await tester.pumpWidget(MaterialApp(
        home: Scaffold(
            body: DictationGuide(
      microphone: (request) async {
        requests.add(request);
        return request;
      },
      accessibility: () async => true,
      requestAccessibility: () async {},
      loadModel: () async {
        loads++;
        return null;
      },
      model: 'Example model',
      loaded: false,
      busy: false,
      shortcut: 'Hold Option',
      pasteShortcut: '⌘ ⇧ V',
      sent: true,
      result: 'Insertion sent. Did the words appear in your chosen field?',
      openSettings: () {},
    ))));
    await tester.pumpAndSettle();
    expect(requests, [false]);
    expect(loads, 0);
    await tester.tap(find.text('Check input'));
    await tester.pumpAndSettle();
    expect(find.text('Input available'), findsOneWidget);
    await tester.tap(find.text('Field stayed empty'));
    await tester.pump();
    expect(find.textContaining('within five minutes'), findsOneWidget);
    await tester.tap(find.text('Text appeared'));
    await tester.pump();
    expect(find.text('Confirmed in your editor.'), findsOneWidget);
  });
}
