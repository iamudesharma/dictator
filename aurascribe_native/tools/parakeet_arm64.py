"""Build the Native-only Parakeet loader from the pinned transcribe.cpp checkout.

Keep the stored pointwise F16 tensors on Apple silicon. Never change the shared
archive, model files or Flutter build. Check the source before adapting it.
"""
import hashlib
from pathlib import Path
import platform
import shutil
import subprocess as sp
import tempfile

root = Path(__file__).resolve().parents[1]
src = root.parent / '.reference/transcribe.cpp'
original = root.parent / '.aurascribe/tools/transcribe-build/src/libtranscribe.a'
dest = root / 'inference/vendor/libtranscribe.a'
revision = '7045d1c0fe7cee37747b2792977421d435e75fca'
digest = '0ea1d8d32493793afe2664de5fbdd4e6e53b9f8115f2da08690946266379fd8f'


def build():
    if platform.machine() != 'arm64' or platform.system() != 'Darwin':
        shutil.copyfile(original, dest)
        return
    source = src / 'src/transcribe-load-common.cpp'
    if (sp.check_output(['git','-C',src,'rev-parse','HEAD'],text=True).strip() != revision
            or hashlib.sha256(source.read_bytes()).hexdigest() != digest):
        raise SystemExit('Review the Native Parakeet loader against the new transcribe.cpp revision.')
    code = source.read_text()
    offset = code.index('    // Key off the classified primary kind',
                        code.index('transcribe_status promote_conv_pw_f16_to_f32_on_cpu'))
    guard = '''    // Apple silicon has native half arithmetic. Keep the mapped weights.
    if (error_tag && std::strcmp(error_tag, "parakeet") == 0) return TRANSCRIBE_OK;
'''
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        path = Path(tmp)
        local, obj, archive = path/source.name, path/(source.name+'.o'), path/dest.name
        local.write_text(code[:offset]+guard+code[offset:])
        sp.run(['xcrun','clang++','-std=c++17','-O3','-DNDEBUG','-arch','arm64',
                '-mmacosx-version-min=13.0','-fPIC','-fvisibility=hidden','-fvisibility-inlines-hidden',
                '-DGGML_USE_CPU','-DGGML_USE_METAL','-DTRANSCRIBE_HAS_BLAS=1',
                '-DTRANSCRIBE_HAS_METAL=1','-DTRANSCRIBE_STATIC','-DTRANSCRIBE_BUILD',
                '-I',src/'include','-I',src/'src','-I',src/'ggml/include',
                '-c',local,'-o',obj],check=True)
        if sp.check_output(['ar','-t',original],text=True).splitlines().count(obj.name) != 1:
            raise SystemExit('Expected one transcribe load object in the shared archive')
        shutil.copyfile(original,archive)
        sp.run(['ar','r',archive,obj],check=True)
        archive.replace(dest)


if __name__ == '__main__':
    build()
