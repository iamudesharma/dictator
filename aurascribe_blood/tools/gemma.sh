# Sourced by build.sh. Only the matching native C header is extracted.
if ! test -f build/engine.h; then
  archive=/private/tmp/aura-gemma-0164.tar.gz
  if ! test -f "$archive"; then
    curl -fsSL https://pub.dev/api/archives/flutter_gemma-0.16.4.tar.gz -o "$archive"
  fi
  echo "aea63ed9ef7e114e4f28bd40fc33ab5463802e5ce31e80526e27efec4fb4d8ae  $archive" | shasum -a 256 -c -
  tar -xOzf "$archive" native/litert_lm/include/engine.h > build/engine.h
fi
echo "12cb807d897ec50ea168201581c34f743784cc840692f82aac3eb2b2d90fade1  build/engine.h" | shasum -a 256 -c -
cp "$frameworks/libGemmaModelConstraintProvider.dylib" "$lib/"
for name in LiteRtLm LiteRtMetalAccelerator; do
  ditto "$frameworks/$name.framework" "$lib/$name.framework"
  codesign --force --sign - "$lib/$name.framework"
done
clang++ -std=c++17 -O2 -Ibuild native/gemma.cpp -F"$lib" -framework LiteRtLm -Wl,-rpath,@executable_path/../Frameworks -o "$bin/gemma"
codesign --force --sign - "$bin/gemma"
