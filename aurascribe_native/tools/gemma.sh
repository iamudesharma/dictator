# Pinned C header only. No Dart or Swift runtime.
echo "12cb807d897ec50ea168201581c34f743784cc840692f82aac3eb2b2d90fade1  build/engine.h" | shasum -a 256 -c -
cp "$frameworks/libGemmaModelConstraintProvider.dylib" "$lib/"
for name in LiteRtLm LiteRtMetalAccelerator; do
  ditto "$frameworks/$name.framework" "$lib/$name.framework"
  codesign --force --sign - "$lib/$name.framework"
done
clang++ -std=c++17 -O2 -Ibuild native/gemma.cpp -F"$lib" -framework LiteRtLm -Wl,-rpath,@executable_path/../Frameworks -o "$bin/gemma"
codesign --force --sign - "$bin/gemma"
