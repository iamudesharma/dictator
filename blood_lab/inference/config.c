#include "vendor/bench.h"
#include "vendor/transcribe.h"
const struct transcribe_model_load_params *lab_model(void){
    static struct transcribe_model_load_params p;
    transcribe_model_load_params_init(&p);
    p.backend=TRANSCRIBE_BACKEND_CPU;
    return &p;
}
const struct transcribe_session_params *lab_session(void){
    static struct transcribe_session_params p;
    transcribe_session_params_init(&p);
    p.n_threads=2;
    p.n_ctx=2048;
    return &p;
}
const struct transcribe_run_params *lab_run(void){
    static struct transcribe_run_params p;
    transcribe_run_params_init(&p);
    p.language="en";
    return &p;
}
