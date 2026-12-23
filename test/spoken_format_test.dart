import 'package:flutter_test/flutter_test.dart';
import 'package:voice_to_text/output/spoken_format.dart';
import 'package:voice_to_text/accessibility/live_text_inserter.dart';

void main() {
  test(
      'formats English quantities, digit strings, currencies and explicit symbols',
      () {
    for (final sample in {
      'It is twenty-five percent.': 'It is 25%.',
      'zero zero five nine': '0059',
      'two million three hundred and forty thousand six hundred and one':
          '2340601',
      'negative three point zero five': '-3.05',
      'forty two rupees': '₹42',
      'at sign plus sign ampersand': '@ + &',
      'meet at work and forward the report':
          'meet at work and forward the report',
      'Already 12.5%': 'Already 12.5%',
      '25%, 0059, at symbol, ampersand.': '25%, 0059, @, &.',
      'two lakh fifty thousand rupees': '₹250000',
      'two plus three equals five': '2 + 3 = 5',
      'Why question mark.': 'Why?',
      'one and two': '1 and 2',
    }.entries) {
      expect(SpokenFormat.format(sample.key), sample.value, reason: sample.key);
    }
  });
  test('append-only live insertion waits for a complete quantity or symbol',
      () async {
    var editor = '';
    final inserter = LiveTextInserter((delta) async {
      editor += delta;
      return true;
    });
    for (final partial in [
      'Paid',
      'Paid twenty',
      'Paid twenty five',
      'Paid twenty five dollars',
      'Paid twenty five dollars at',
      'Paid twenty five dollars at sign'
    ]) {
      inserter.enqueue(SpokenFormat.stablePrefix(partial));
    }
    inserter.enqueue(SpokenFormat.format('Paid twenty five dollars at sign'));
    await inserter.finish();
    expect(editor, r'Paid $25 @');
  });
}
