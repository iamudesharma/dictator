#include "vendor/bench.h"
#include "vendor/sherpa.h"
#define M "../.aurascribe/models/moonshine_tiny_int8/"
const SherpaOnnxOfflineRecognizerConfig *lab_config(void) {
    static const SherpaOnnxOfflineRecognizerConfig cfg={
        .feat_config={16000,80},
        .model_config={.moonshine={M"preprocess.onnx",M"encode.int8.onnx",M"uncached_decode.int8.onnx",M"cached_decode.int8.onnx",NULL},
            .tokens=M"tokens.txt",.num_threads=2,.provider="cpu"},
        .decoding_method="greedy_search"};
    return &cfg;
}
const char *lab_text(const SherpaOnnxOfflineRecognizerResult *r){return r->text;}
