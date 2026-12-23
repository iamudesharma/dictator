#include "vendor/bench.h"
#include "vendor/whisper.h"
// Large SDK records passed by value. Keep their exact layout in the C header.
struct whisper_context *lab_load(const char *path) {
    struct whisper_context_params cfg=whisper_context_default_params();
    cfg.use_gpu=false;
    return whisper_init_from_file_with_params(path,cfg);
}
int lab_full(struct whisper_context *ctx,const float *samples,int n) {
    struct whisper_full_params p=whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    p.n_threads=2;
    p.language="en";
    p.no_context=true;
    p.print_progress=p.print_realtime=p.print_timestamps=false;
    return whisper_full(ctx,p,samples,n);
}
