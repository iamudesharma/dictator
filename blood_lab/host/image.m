// SDK layout, real-time atomics and AVFoundation completion block only.
// No PCM copies, files, network or recognition in the mic probe.
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import <stdatomic.h>
static atomic_uint frames;
static AudioStreamBasicDescription fmt = {16000, kAudioFormatLinearPCM,
    kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 2,1,2,1,16,0};
const AudioStreamBasicDescription *lab_format(void) { return &fmt; }
static void count(void *arg,AudioQueueRef q,AudioQueueBufferRef b,
                  const AudioTimeStamp *t,UInt32 n,const AudioStreamPacketDescription *p) {
    atomic_fetch_add_explicit(&frames,b->mAudioDataByteSize/2,memory_order_relaxed);
    AudioQueueEnqueueBuffer(q,b,0,NULL);
}
AudioQueueInputCallback lab_counter(void) { return count; }
unsigned lab_frames(void) { return atomic_load(&frames); }
void lab_permission(void) {
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL granted){}];
}
