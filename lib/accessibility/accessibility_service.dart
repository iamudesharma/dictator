import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

/// Dart-side bridge to the native Swift AccessibilityPlugin.
/// Handles text insertion into the currently focused system-wide text field.
class AccessibilityService {
  bool smartSpacing = false;
  bool returnToApp = true;
  bool terminalPaste = false;
  bool restoreClipboard = true;
  static const _channel = MethodChannel('com.aurascribe/accessibility');

  Future<Map<String, String>> frontmostApplication() async {
    final value =
        await _channel.invokeMapMethod<String, String>('frontmostApplication');
    return value ?? {};
  }

  /// Pin the application and native focused element before showing any feedback.
  Future<Map<String, String>> captureDictationTarget() async =>
      await _channel.invokeMapMethod<String, String>('beginDictationTarget') ??
      {};
  Future<void> releaseDictationTarget() =>
      _channel.invokeMethod<void>('endDictationTarget');

  /// Check if Accessibility permission has been granted.
  Future<bool> hasPermission() async {
    try {
      final result = await _channel.invokeMethod<bool>('checkPermission');
      final granted = result ?? false;
      debugPrint('[AuraScribe][Accessibility] checkPermission → $granted');
      return granted;
    } catch (e, st) {
      debugPrint('[AuraScribe][Accessibility] checkPermission failed: $e\n$st');
      return false;
    }
  }

  /// Open System Settings → Privacy & Security → Accessibility.
  Future<void> requestPermission() async {
    debugPrint(
        '[AuraScribe][Accessibility] requestPermission → opening System Settings');
    try {
      await _channel.invokeMethod('requestPermission');
    } catch (e, st) {
      debugPrint(
          '[AuraScribe][Accessibility] requestPermission failed: $e\n$st');
    }
  }

  /// Replaces the user's prior text selection in the app that was active when
  /// [copySelectedText] ran. Activates that app before pasting.
  Future<bool> replaceSelectedText(String text) async {
    debugPrint(
      '[AuraScribe][Accessibility] replaceSelectedText (${text.length} chars) → native',
    );
    try {
      final result = await _channel.invokeMethod<bool>('replaceSelectedText', {
        'text': text,
        'smartSpacing': smartSpacing,
        'returnToApp': returnToApp,
        'terminalPaste': terminalPaste,
        'restoreClipboard': restoreClipboard
      });
      final usedAx = result ?? false;
      debugPrint(
        '[AuraScribe][Accessibility] replaceSelectedText native result: usedAx=$usedAx',
      );
      return usedAx;
    } catch (e, st) {
      debugPrint(
          '[AuraScribe][Accessibility] replaceSelectedText channel error: $e\n$st');
      return false;
    }
  }

  /// Insert [text] into the currently focused text field.
  /// Returns true for AX insertion, false for native paste or Unicode input.
  Future<bool> insertText(String text, {bool explicitPaste = false}) async {
    debugPrint(
      '[AuraScribe][Accessibility] insertText (${text.length} chars) → native',
    );
    try {
      final result = await _channel.invokeMethod<bool>('insertText', {
        'explicitPaste': explicitPaste,
        'text': text,
        'smartSpacing': smartSpacing,
        'returnToApp': returnToApp,
        'terminalPaste': terminalPaste,
        'restoreClipboard': restoreClipboard
      });
      final usedAx = result ?? false;
      debugPrint(
          '[AuraScribe][Accessibility] insertText native result: usedAx=$usedAx');
      return usedAx;
    } catch (e, st) {
      debugPrint(
          '[AuraScribe][Accessibility] insertText channel error: $e\n$st');
      rethrow;
    }
  }

  /// Grabs the currently selected text by simulating Cmd+C natively.
  /// Returns the selected text, or null if copy fails or no text is selected.
  Future<String?> copySelectedText() async {
    debugPrint('[AuraScribe][Accessibility] copySelectedText → native');
    try {
      final result = await _channel.invokeMethod<String>('copySelectedText');
      debugPrint(
          '[AuraScribe][Accessibility] copySelectedText native result: ${result?.length ?? 0} chars');
      return result;
    } catch (e, st) {
      debugPrint(
          '[AuraScribe][Accessibility] copySelectedText channel error: $e\n$st');
      return null;
    }
  }
}
