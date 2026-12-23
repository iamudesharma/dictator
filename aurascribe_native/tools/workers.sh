mkdir -p {inference,sherpa}/vendor
cp native/sherpa.h sherpa/vendor/
cp "$frameworks"/{libsherpa-onnx-c-api,libonnxruntime.1.24.4}.dylib sherpa/vendor/
cp ../.reference/transcribe.cpp/include/transcribe.h inference/vendor/
base=../.aurascribe/tools/transcribe-build
cp "$base"/src/libtranscribe.a "$base"/ggml/src/{libggml,libggml-base,libggml-cpu,ggml-metal/libggml-metal}.a inference/vendor/
python3 tools/parakeet_arm64.py
for d in inference sherpa; do
 cp native/bench.h "$d/vendor/"
 (cd "$d"; "$B" build "$d.main" -o "../$bin/$d")
 if [[ $d == sherpa ]]; then install_name_tool -add_rpath "@executable_path/../Frameworks" "$bin/$d"; fi
 codesign --force --sign - "$bin/$d"
done
