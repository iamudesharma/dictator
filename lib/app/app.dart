import 'package:material_ui/material_ui.dart';

import '../l10n/app_localizations.dart';

import 'package:flutter/services.dart';

import '../app/dictation_orchestrator.dart';
import '../shared/app_theme.dart';
import '../shared/smart_command_hud.dart';
import '../settings/settings_screen.dart';
import '../settings/dictation_guide.dart';
import '../hotkeys/shortcut_binding.dart';
import '../settings/settings_service.dart';
import '../hotkeys/hotkey_service.dart';
import '../accessibility/accessibility_service.dart';
import '../grammar/grammar_service.dart';
import '../transcription/transcription_service.dart';

class AuraScribeApp extends StatelessWidget {
  final DictationOrchestrator orchestrator;
  final SettingsService settings;
  final HotkeyService hotkeyService;
  final AccessibilityService accessibility;
  final TranscriptionService transcriptionService;
  final GrammarService grammarService;

  const AuraScribeApp({
    super.key,
    required this.orchestrator,
    required this.settings,
    required this.hotkeyService,
    required this.accessibility,
    required this.transcriptionService,
    required this.grammarService,
  });

  @override
  Widget build(BuildContext context) {
    return ValueListenableBuilder<bool>(
      valueListenable: orchestrator.settingsTreeVisible,
      builder: (context, visible, _) => visible
          ? ListenableBuilder(
              listenable: Listenable.merge([
                orchestrator,
                AppLocalizations.instance,
              ]),
              builder: (context, _) => MaterialApp(
                title: 'AuraScribe',
                builder: auraCupertinoTheme,
                locale: AppLocalizations.instance.locale,
                supportedLocales: AppLocalizations.supportedLocales,
                localizationsDelegates: GlobalMaterialLocalizations.delegates,
                debugShowCheckedModeBanner: false,
                theme: auraTheme(Brightness.light),
                darkTheme: auraTheme(Brightness.dark),
                themeMode: switch (settings.appearance) {
                  'light' => ThemeMode.light,
                  'dark' => ThemeMode.dark,
                  _ => ThemeMode.system,
                },
                home: AuraScribeHome(
                  orchestrator: orchestrator,
                  settings: settings,
                  hotkeyService: hotkeyService,
                  accessibility: accessibility,
                  transcriptionService: transcriptionService,
                  grammarService: grammarService,
                ),
              ),
            )
          : const SizedBox.shrink(),
    );
  }
}

class AuraScribeHome extends StatelessWidget {
  final DictationOrchestrator orchestrator;
  final SettingsService settings;
  final HotkeyService hotkeyService;
  final AccessibilityService accessibility;
  final TranscriptionService transcriptionService;
  final GrammarService grammarService;

  const AuraScribeHome({
    super.key,
    required this.orchestrator,
    required this.settings,
    required this.hotkeyService,
    required this.accessibility,
    required this.transcriptionService,
    required this.grammarService,
  });

  @override
  Widget build(BuildContext context) {
    return CallbackShortcuts(
      bindings: {
        const SingleActivator(
          LogicalKeyboardKey.keyD,
          meta: true,
          shift: true,
        ): () => orchestrator.openStory(
          orchestrator.settingsDrafts['story'] ?? 'hud-ready',
        ),
      },
      child: Focus(
        autofocus: true,
        child: Scaffold(
          backgroundColor: Colors.transparent,
          body: ListenableBuilder(
            listenable: orchestrator,
            builder: (context, _) {
              return Stack(
                children: [
                  if (!orchestrator.settingsTreeVisible.value)
                    const SizedBox.shrink()
                  else if (orchestrator.currentView == AppView.smartCommands)
                    SmartCommandHUD(orchestrator: orchestrator)
                  else if (orchestrator.currentView == AppView.guide)
                    ListenableBuilder(
                        listenable: transcriptionService,
                        builder: (context, _) => DictationGuide(
                              microphone: (request) =>
                                  orchestrator.checkMicrophone(request: request),
                              accessibility: accessibility.hasPermission,
                              requestAccessibility: accessibility.requestPermission,
                              loadModel: transcriptionService.ensureLoaded,
                              model: transcriptionService.modelLabel,
                              loaded: transcriptionService.isLoaded,
                              busy: !orchestrator.isAvailable ||
                                  transcriptionService.isLoading,
                              shortcut: orchestrator.guideShortcut,
                              pasteShortcut: settings
                                  .shortcuts[ShortcutAction.pasteLast]!.label,
                              result: orchestrator.guideResult,
                              sent: orchestrator.guideSent,
                              openSettings: () => orchestrator.showSettings(),
                            ))
                  else
                    SettingsScreen(
                      orchestrator: orchestrator,
                      settings: settings,
                      hotkeyService: hotkeyService,
                      accessibility: accessibility,
                      transcriptionService: transcriptionService,
                      grammarService: grammarService,
                    ),
                ],
              );
            },
          ),
        ),
      ),
    );
  }
}
