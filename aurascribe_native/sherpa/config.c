#include "vendor/bench.h"
#include "vendor/sherpa.h"
#include <limits.h>
#include <stdio.h>
const SherpaOnnxOfflineRecognizerConfig *lab_config(const char *dir) {
  static char paths[5][PATH_MAX];
  const char *files[] = {"preprocess.onnx", "encode.int8.onnx", "uncached_decode.int8.onnx",
                         "cached_decode.int8.onnx", "tokens.txt"};
  for (int i = 0; i < 5; i++)
    if (snprintf(paths[i], PATH_MAX, "%s/%s", dir, files[i]) >= PATH_MAX)
      return NULL;
  static const SherpaOnnxOfflineRecognizerConfig cfg = {
      .feat_config = {16000, 80},
      .model_config = {.moonshine = {paths[0], paths[1], paths[2], paths[3], NULL},
                       .tokens = paths[4],
                       .num_threads = 2,
                       .provider = "cpu"},
      .decoding_method = "greedy_search"};
  return &cfg;
}
const char *lab_text(const SherpaOnnxOfflineRecognizerResult *r) { return r->text; }
