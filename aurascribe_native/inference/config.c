#include "vendor/bench.h"
#include "vendor/transcribe.h"
const struct transcribe_model_load_params *lab_model(void) {
  static struct transcribe_model_load_params p;
  transcribe_model_load_params_init(&p);
  p.backend = TRANSCRIBE_BACKEND_CPU;
  return &p;
}
const struct transcribe_session_params *lab_session(const struct transcribe_model *model, int threads) {
  static struct transcribe_session_params p;
  transcribe_session_params_init(&p);
  // This worker also serves Whisper. Only Parakeet gets the tuned budget.
  p.n_threads = strcmp(transcribe_model_arch_string(model), "parakeet") == 0 ? threads : 2;
  p.n_ctx = 2048;
  return &p;
}
const struct transcribe_run_params *lab_run(void) {
  static struct transcribe_run_params p;
  transcribe_run_params_init(&p);
  p.language = "en";
  return &p;
}

#include <unistd.h>
// EOF is the parent's release signal. Do not decode after a parent crash.
int lab_wait_clip(void) {
  return getchar() == EOF && feof(stdin) && getppid() != 1 ? 0 : -1;
}
