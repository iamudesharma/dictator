#include "../native/live.h"
#include "sherpa.h"
#include <cassert>
#include <thread>
#include <chrono>
int main(int argc,char **argv) {
    assert(argc==3);
    std::string path(argv[2]);
    auto wave=SherpaOnnxReadWave(argv[1]);
    assert(wave && wave->sample_rate==16000);
    std::ofstream growing(path,std::ios::binary);
    std::thread writer([&]{
        std::ifstream src(argv[1],std::ios::binary);
        char bytes[8191];
        while (src.read(bytes,sizeof(bytes)) || src.gcount()) {
            growing.write(bytes,src.gcount());
            growing.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(6));
        }
        growing.close();
        std::ofstream marker(path+".done");
    });
    int seen=0, early=0;
    bool ok=follow(path,[&](const float* pcm,int n){
        if (access((path+".done").c_str(),F_OK)) early++;
        for(int i=0;i<n;i++) {
            assert(seen<wave->num_samples && pcm[i]==wave->samples[seen]);
            seen++;
        }
    });
    writer.join();
    assert(ok && early && seen==wave->num_samples);
    std::printf("passed %d PCM samples, %d live chunks\n",seen,early);
    SherpaOnnxFreeWave(wave);
    std::remove(path.c_str());
    std::remove((path+".done").c_str());
}
