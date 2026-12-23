#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <mach/mach.h>
#include <time.h>
static uint64_t last;
void lab_mark(int phase) {
    task_vm_info_data_t v = {0};
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if(task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&v, &n)!=KERN_SUCCESS) abort();
    uint64_t now=clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    fprintf(stderr,"sample %d %.3f %llu\n",phase,last?(now-last)/1e6:0.,(unsigned long long)v.phys_footprint);
    last=now;
}
