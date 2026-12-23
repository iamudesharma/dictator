#pragma once
#include <fstream>
#include <string>
#include <vector>
#include <unistd.h>
#include <cstdint>
#include <cstring>

// AVAudioRecorder rewrites RIFF lengths on close. Walk chunk headers rather
// than assuming a 44-byte header, and never read past the current file size.
inline long pcm_offset(FILE *f) {
    unsigned char header[12];
    std::rewind(f);
    if (std::fread(header,1,12,f)!=12 || std::memcmp(header,"RIFF",4) ||
        std::memcmp(header+8,"WAVE",4)) return -1;
    while (std::ftell(f)<65536 && std::fread(header,1,8,f)==8) {
        if (!std::memcmp(header,"data",4)) return std::ftell(f);
        uint32_t n;
        std::memcpy(&n,header+4,4);
        if (n>65536 || std::fseek(f,n+(n&1),SEEK_CUR)) break;
    }
    return -1;
}

template<typename Feed> bool follow(const std::string &path, Feed feed) {
    auto f = std::fopen(path.c_str(),"rb");
    if (!f) return false;
    long start = -1, consumed = 0;
    const std::string marker = path+".done";
    for (;;) {
        if (getppid()==1 || access(path.c_str(),F_OK)!=0) break;
        const bool done = access(marker.c_str(),F_OK)==0;
        if (start<0) start = pcm_offset(f);
        if (start>=0) {
            int16_t pcm[1600];
            float samples[1600];
            std::fseek(f,start+consumed,SEEK_SET);
            size_t n = std::fread(pcm,sizeof(int16_t),1600,f);
            if (n && (done || n==1600)) {
                for (size_t i=0;i<n;i++) samples[i]=float(pcm[i])/32768.0f;
                feed(samples,int(n));
                consumed += 2*n;
                continue;
            }
        }
        if (done) break;
        usleep(50000);
    }
    std::fclose(f);
    return consumed>0;
}
