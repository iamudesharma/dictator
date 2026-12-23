"""Build native adapters from the checkout without loading or editing Flutter."""
import ast, json, pathlib, re, plistlib
P = pathlib.Path
runner = P('../macos/Runner')
out = P('build')
for component in ['Accessibility','Capture','VoiceFilter','Update']:
    filename = component+'Plugin.swift'
    src = (runner/filename).read_text()
    src = re.sub(r'    static func register\(with registrar:.*?\n    }\n', '', src, flags=re.S)
    src = re.sub(r'        case "setProjectRoot":.*?        case "launchAtLogin":', '        case "launchAtLogin":', src, flags=re.S)
    src = src.replace("com.aurascribe.huggingface","com.aurascribe.blood.huggingface")
    src = src.replace('import FlutterMacOS','').replace(', FlutterPlugin', ', NativeService')
    src = src.replace('private static var channel: FlutterMethodChannel?', 'var emit: ((String) -> Void)?')
    src = re.sub(r'HotkeyPlugin.channel\?\.invokeMethod\(("[^"]+"), arguments: nil\)',r'self.emit?(\1)',src)
    src = src.replace('FlutterMethodCall','Request').replace('FlutterResult','Reply').replace('FlutterError','Problem')
    src = src.replace('FlutterMethodNotImplemented','Problem(code:"unsupported",message:call.method,details:nil)')
    src = re.sub(r'        let compiled = URL.*?audio-output-lease.json"\)', '        return Store.root.appendingPathComponent("audio/audio-output-lease.json")',src,flags=re.S)
    src = src.replace('appendingPathComponent("AuraScribe.app")','appendingPathComponent("AuraScribe Blood.app")')
    src = re.sub(r'^ +print\("\[(?:Hotkey|Accessibility)Plugin\].*?\n','',src,flags=re.M)
    assert 'Flutter' not in src
    (out/filename).write_text(src)
records = []
for args in re.findall(r'GgufModel\((.*?)\)',P('../lib/transcription/gguf_catalog.dart').read_text().split('const ggufCatalog =')[1], re.S):
    records.append(dict(zip(['id','name','architecture','repo','revision','filename','bytes','sha256'],ast.literal_eval('('+args+')'))))
assert len(records) >= 16
res = out/'AuraScribe Blood.app/Contents/Resources'
(res/'models.json').write_text(json.dumps(records))
(res/'project.txt').write_text(str(P('..').resolve()))
(res.parent/'Info.plist').write_bytes(plistlib.dumps(dict(CFBundleName='AuraScribe Blood',CFBundleExecutable='AuraBlood',
    CFBundleIdentifier='com.aurascribe.blood.experimental',CFBundleVersion='1',CFBundleShortVersionString='0.1.0',
    CFBundleIconFile="Aura.icns",CFBundlePackageType='APPL',LSUIElement=True,LSMinimumSystemVersion='13.0',
    NSMicrophoneUsageDescription='Record speech for offline dictation and meetings.',
    NSAudioCaptureUsageDescription='Include Mac sound in a meeting when requested.')))
