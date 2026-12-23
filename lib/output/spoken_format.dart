// English inverse text normalization for prose emitted by local speech engines.
class SpokenFormat {
  static const _small =
      'zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen';
  static const _tens = 'twenty thirty forty fifty sixty seventy eighty ninety';
  static final _values = {
    for (final (i, word) in _small.split(' ').indexed) word: i,
    for (final (i, word) in _tens.split(' ').indexed) word: (i + 2) * 10,
  };
  static const _scales = {
    'billion': 1000000000,
    'million': 1000000,
    'crore': 10000000,
    'lakh': 100000,
    'thousand': 1000
  };
  static const _symbols = {
    'at sign': '@',
    'at symbol': '@',
    'hash symbol': '#',
    'plus symbol': '+',
    'dollar symbol': r'$',
    'hash sign': '#',
    'number sign': '#',
    'plus sign': '+',
    'minus sign': '-',
    'equal sign': '=',
    'equals sign': '=',
    'dollar sign': r'$',
    'percent sign': '%',
    'ampersand': '&',
    'underscore': '_',
    'forward slash': '/',
    'backslash': '\\',
    'asterisk': '*',
    'question mark': '?',
    'exclamation mark': '!',
    'exclamation point': '!',
  };
  static final _symbolPattern =
      RegExp(r'\b(' + _symbols.keys.join('|') + r')\b', caseSensitive: false);
  static final _numberStart =
      RegExp(r'\b(' + _values.keys.join('|') + r')\b', caseSensitive: false);
  static final _next = RegExp(r'[ -]+([a-z]+)\b', caseSensitive: false);

  static String format(String text) {
    final out = StringBuffer();
    var offset = 0;
    for (final start in _numberStart.allMatches(text)) {
      if (start.start < offset) continue;
      out.write(text.substring(offset, start.start));
      var end = start.end;
      var group = _values[start[0]!.toLowerCase()]!;
      var total = 0;
      var limit = 1000000001;
      var canAddUnit = group >= 20;
      var canAddSmall = false;
      var digits = '';
      while (true) {
        var next = _next.matchAsPrefix(text, end);
        if (next == null) break;
        var word = next[1]!.toLowerCase();
        if (word == 'and' && (canAddSmall || (group == 0 && total > 0))) {
          next = _next.matchAsPrefix(text, next.end);
          if (next == null) break;
          word = next[1]!.toLowerCase();
          if (!_values.containsKey(word)) break;
        }
        final value = _values[word];
        final scale = _scales[word];
        if (digits.isNotEmpty) {
          if (value == null || value > 9) break;
          digits += value.toString();
        } else if (word == 'hundred' && group >= 1 && group <= 9) {
          group *= 100;
          canAddSmall = true;
          canAddUnit = false;
        } else if (scale != null && scale < limit && group > 0) {
          total += group * scale;
          limit = scale;
          group = 0;
          canAddSmall = true;
          canAddUnit = false;
        } else if (value != null &&
            (canAddSmall || (canAddUnit && value > 0 && value < 10))) {
          group += value;
          canAddSmall = false;
          canAddUnit = value >= 20;
        } else if (value != null && value < 10 && total == 0 && group < 10) {
          digits = '$group$value';
        } else {
          break;
        }
        end = next.end;
      }
      out.write(digits.isEmpty ? (total + group).toString() : digits);
      offset = end;
    }
    out.write(text.substring(offset));
    var result = out.toString().replaceAllMapped(
        RegExp(r'\b(\d+) point (\d+)\b', caseSensitive: false),
        (m) => '${m[1]}.${m[2]}');
    result = result.replaceAllMapped(
        RegExp(r'\b(\d+(?:\.\d+)?) (?:percent(?: sign)?|per cent)\b',
            caseSensitive: false),
        (m) => '${m[1]}%');
    result = result.replaceAllMapped(
        RegExp(
            r'\b(\d+(?:\.\d+)?) (dollars?|euros?|pounds? sterling|rupees?)\b',
            caseSensitive: false),
        (m) => '${_currency[m[2]![0].toLowerCase()]}${m[1]}');
    result = result.replaceAllMapped(
        RegExp(r'\bnegative (\d+(?:\.\d+)?)\b', caseSensitive: false),
        (m) => '-${m[1]}');
    result = result.replaceAllMapped(
        RegExp(r'(?<=\d) (plus|minus|times|divided by|equals) (?=-?\d)',
            caseSensitive: false),
        (m) => ' ${_operators[m[1]!.toLowerCase()]} ');
    result = result.replaceAllMapped(
        RegExp(r'\bminus (\d+(?:\.\d+)?)\b', caseSensitive: false),
        (m) => '-${m[1]}');
    result = result.replaceAllMapped(
        RegExp(r'\s+(question mark|exclamation (?:mark|point))\b\.?',
            caseSensitive: false),
        (m) => _symbols[m[1]!.toLowerCase()]!);
    return result.replaceAllMapped(
        _symbolPattern, (m) => _symbols[m[0]!.toLowerCase()]!);
  }

  // A partial ending in "twenty" or "at" can change on the next decode.
  // Keep the unfinished phrase until a subsequent ordinary word closes it.
  static const _operators = {
    'plus': '+',
    'minus': '-',
    'times': '×',
    'divided by': '÷',
    'equals': '='
  };
  static const _currency = {'d': r'$', 'e': '€', 'p': '£', 'r': '₹'};
  static final _unstable = {
    'minus',
    'negative',
    'plus',
    'times',
    'divided',
    'by',
    'equals',
    ..._values.keys,
    ..._scales.keys,
    'hundred',
    'and',
    'point',
    'per',
    'cent',
    'percent',
    for (final phrase in _symbols.keys) ...phrase.split(' '),
  };
  static String stablePrefix(String partial) {
    var end = partial.length;
    for (final match in RegExp(r'\S+').allMatches(partial).toList().reversed) {
      final word =
          match[0]!.toLowerCase().replaceFirst(RegExp(r'[.,!?;:]+$'), '');
      if (!word.split('-').every((w) =>
          _unstable.contains(w) || RegExp(r'^\d+(?:\.\d+)?$').hasMatch(w))) {
        break;
      }
      end = match.start;
    }
    return format(partial.substring(0, end).trimRight());
  }
}
