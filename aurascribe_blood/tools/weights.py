"""Refresh public model manifests without downloading model weights or using credentials."""
import hashlib, json, pathlib, subprocess
def get(url):
    return subprocess.check_output(['curl','--max-time','35','-fsSL',url])
models={}
def register(repo, entries, rev="main"):
    meta=json.loads(get(f'https://huggingface.co/api/models/{repo}/revision/{rev}?blobs=true'))
    sha=meta['sha']
    for key, name, folder, inputs in entries:
        assets=[]
        for remote, local in inputs.items():
            f=next(x for x in meta['siblings'] if x['rfilename']==remote)
            digest=f.get('lfs',{}).get('sha256')
            if not digest:
                assert f['size'] < 2_000_000
                digest=hashlib.sha256(get(f'https://huggingface.co/{repo}/resolve/{sha}/{remote}')).hexdigest()
            assert len(digest)==64 and f['size']>0
            assets.append(dict(id=key,name=name,architecture=folder,repo=repo,revision=sha,filename=remote,bytes=f['size'],sha256=digest,localName=local))
        models.setdefault(key,[]).extend(assets)
        print(key,sum(x['bytes'] for x in assets),flush=True)
def same(files):
    return {x:x for x in files.split()}
sources=[
('ggerganov/whisper.cpp',[(id,'Whisper '+id,'whisper',same('ggml-'+id+'.bin')) for id in ('tiny.en','tiny','base','small')]),
('csukuangfj/sherpa-onnx-moonshine-tiny-en-int8',[('moonshine','Moonshine Tiny INT8','moonshine_tiny_int8',same('preprocess.onnx encode.int8.onnx uncached_decode.int8.onnx cached_decode.int8.onnx tokens.txt'))],'bf2b762c076d8ea61e2af0b3851c9564fb77552e'),
('csukuangfj/sherpa-onnx-nemotron-speech-streaming-en-0.6b-int8-2026-01-14',[('nemotron','Nemotron 3.5','nemotron_3.5_0.6b_int8',same('encoder.int8.onnx decoder.int8.onnx joiner.int8.onnx tokens.txt'))]),
('litert-community/gemma-4-E2B-it-litert-lm',[('gemma','Gemma 4 E2B','gemma_4_e2b',same('gemma-4-E2B-it.litertlm'))]),
('litert-community/gemma-3-270m-it',[('grammar','Gemma grammar','grammar',same('gemma3-270m-it-q8.litertlm'))]),
('csukuangfj/sherpa-onnx-pyannote-segmentation-3-0',[('speakers','Speaker analysis','diarization',{'model.int8.onnx':'segmentation.int8.onnx'})],'9403a6902bb58e3d5ae8c7e77c3422de279db2e0'),
('csukuangfj/speaker-embedding-models',[('speakers','Speaker analysis','diarization',{'nemo_en_titanet_small.onnx':'titanet-small.onnx'})],'0743f301363dec56491a490f6d6cbc9d67f9a3bf')]
failed=False
for source in sources:
    try: register(*source)
    except Exception as err: print(source[0],repr(err),flush=True); failed=True
pathlib.Path('build/partial.json' if failed else 'weights.json').write_text(json.dumps(models,indent=2)+'\n')
