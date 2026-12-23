// Separate process: release ONNX allocations (including thread pools) on exit.
#include "sherpa.h"
#include "live.h"
#include <cstdio>
#include <string>
#include <algorithm>

int main(int argc, char **argv) {
    if (argc != 4) return 64;
    std::string base = std::string(argv[2]) + "/";
    auto tokens = base+"tokens.txt";
    const bool warm = std::string(argv[1]) == "warm";
    const bool rolling = std::string(argv[1]) == "moonlive";
    const bool live = warm || rolling || std::string(argv[1]) == "live";
    auto wave = live ? nullptr : SherpaOnnxReadWave(argv[3]);
    if (!live && (!wave || wave->sample_rate != 16000 || wave->num_samples <= 0)) return 65;
    std::string text;
    if (warm || rolling || std::string(argv[1]) == "moonshine") {
        auto pre = base+"preprocess.onnx", enc = base+"encode.int8.onnx";
        auto uncached = base+"uncached_decode.int8.onnx", cached = base+"cached_decode.int8.onnx";
        SherpaOnnxOfflineRecognizerConfig cfg{};
        cfg.feat_config = {16000, 80};
        cfg.model_config.moonshine = {pre.c_str(), enc.c_str(), uncached.c_str(), cached.c_str(), nullptr};
        cfg.model_config.tokens = tokens.c_str();
        cfg.model_config.num_threads = 2;
        cfg.model_config.provider = "cpu";
        cfg.decoding_method = "greedy_search";
        auto r = SherpaOnnxCreateOfflineRecognizer(&cfg);
        if (!r) return 66;
        auto decode = [&](const float *samples, int count) {
            auto s = SherpaOnnxCreateOfflineStream(r);
            if (!s) return false;
            SherpaOnnxAcceptWaveformOffline(s,16000,samples,count);
            SherpaOnnxDecodeOfflineStream(r,s);
            auto result = SherpaOnnxGetOfflineStreamResult(s);
            if (result) {
                text = result->text;
                SherpaOnnxDestroyOfflineRecognizerResult(result);
            }
            SherpaOnnxDestroyOfflineStream(s);
            return result != nullptr;
        };
        if (warm) {
            const std::string dir = std::string(argv[3])+"/";
            const std::string input = dir+"input.wav";
            std::ofstream(dir+"ready") << "ready";
            while (getppid()!=1) {
                if (access(input.c_str(),F_OK)!=0) { usleep(20000); continue; }
                auto clip = SherpaOnnxReadWave(input.c_str());
                if (!clip || clip->sample_rate!=16000 || clip->num_samples<=0 ||
                    !decode(clip->samples,clip->num_samples)) return 65;
                SherpaOnnxFreeWave(clip);
                if (std::remove(input.c_str())) return 70;
                std::ofstream(dir+"pending") << text;
                if (std::rename((dir+"pending").c_str(),(dir+"result").c_str())) return 70;
            }
            return 0;
        }
        if (rolling) {
            std::vector<float> audio;
            const std::string path(argv[3]), preview = path+".live";
            size_t next = 32000;
            if (!follow(path,[&](const float *data,int count) {
                audio.insert(audio.end(),data,data+count);
                // Bound speculative CPU work on long recordings. Final decode
                // always includes all audio, including the last short buffer.
                if (audio.size()<next || audio.size()>480000 ||
                    access((path+".done").c_str(), F_OK)==0) return;
                next += std::max<size_t>(24000,audio.size()/4);
                if (decode(audio.data(),int(audio.size()))) {
                    std::ofstream(preview+".next") << text;
                    std::rename((preview+".next").c_str(),preview.c_str());
                }
            })) return 69;
            if (!decode(audio.data(),int(audio.size()))) return 68;
        } else if (!decode(wave->samples,wave->num_samples)) return 68;
        SherpaOnnxDestroyOfflineRecognizer(r);
    } else if (live || std::string(argv[1]) == "nemotron") {
        auto enc = base+"encoder.int8.onnx", dec = base+"decoder.int8.onnx", join = base+"joiner.int8.onnx";
        SherpaOnnxOnlineRecognizerConfig cfg{};
        cfg.feat_config = {16000, 80};
        cfg.model_config.transducer = {enc.c_str(), dec.c_str(), join.c_str()};
        cfg.model_config.tokens = tokens.c_str();
        cfg.model_config.num_threads = 4;
        cfg.model_config.provider = "cpu";
        cfg.decoding_method = "greedy_search";
        auto r = SherpaOnnxCreateOnlineRecognizer(&cfg);
        if (!r) return 66;
        auto s = SherpaOnnxCreateOnlineStream(r);
        if (!s) return 67;
        auto drain = [&] {
            while (SherpaOnnxIsOnlineStreamReady(r,s)) SherpaOnnxDecodeOnlineStream(r,s);
        };
        if (live) {
            std::string preview = std::string(argv[3])+".live";
            int ticks = 0;
            if (!follow(argv[3],[&](const float *data,int size){
                SherpaOnnxOnlineStreamAcceptWaveform(s,16000,data,size);
                drain();
                if (++ticks%3 != 0) return;
                auto partial = SherpaOnnxGetOnlineStreamResult(r,s);
                if (partial) {
                    std::ofstream(preview+".next") << partial->text;
                    std::rename((preview+".next").c_str(),preview.c_str());
                    SherpaOnnxDestroyOnlineRecognizerResult(partial);
                }
            })) return 69;
        } else for(int i=0;i<wave->num_samples;i+=1600) {
            SherpaOnnxOnlineStreamAcceptWaveform(s,16000,wave->samples+i,std::min(1600,wave->num_samples-i));
            drain();
        }
        float zeros[8000]{};
        SherpaOnnxOnlineStreamAcceptWaveform(s,16000,zeros,8000);
        SherpaOnnxOnlineStreamInputFinished(s);
        drain();
        auto result = SherpaOnnxGetOnlineStreamResult(r,s);
        if (!result) return 68;
        text = result->text;
        SherpaOnnxDestroyOnlineRecognizerResult(result);
        SherpaOnnxDestroyOnlineStream(s);
        SherpaOnnxDestroyOnlineRecognizer(r);
    } else if (std::string(argv[1]) == "diarize") {
        auto seg = base+"segmentation.int8.onnx", emb = base+"titanet-small.onnx";
        SherpaOnnxOfflineSpeakerDiarizationConfig cfg{};
        cfg.segmentation.pyannote.model = seg.c_str();
        cfg.segmentation.num_threads = 2;
        cfg.segmentation.provider = "cpu";
        cfg.embedding.model = emb.c_str();
        cfg.embedding.num_threads = 2;
        cfg.embedding.provider = "cpu";
        cfg.clustering = {-1,0.5f};
        auto d = SherpaOnnxCreateOfflineSpeakerDiarization(&cfg);
        if (!d) return 66;
        auto result = SherpaOnnxOfflineSpeakerDiarizationProcess(d,wave->samples,wave->num_samples);
        if (!result) return 67;
        int count = SherpaOnnxOfflineSpeakerDiarizationResultGetNumSegments(result);
        auto spans = SherpaOnnxOfflineSpeakerDiarizationResultSortByStartTime(result);
        if (count && !spans) return 68;
        std::printf("[");
        for(int i=0; i<count; ++i)
            std::printf("%s{\"start\":%.3f,\"end\":%.3f,\"speaker\":%d}",i?",":"",spans[i].start,spans[i].end,spans[i].speaker);
        std::printf("]");
        if (spans) SherpaOnnxOfflineSpeakerDiarizationDestroySegment(spans);
        SherpaOnnxOfflineSpeakerDiarizationDestroyResult(result);
        SherpaOnnxDestroyOfflineSpeakerDiarization(d);
    } else return 64;
    if (wave) SherpaOnnxFreeWave(wave);
    std::puts(text.c_str());
}
