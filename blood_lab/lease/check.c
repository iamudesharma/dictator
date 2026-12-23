#include "lease.h"
#include <assert.h>
int main(void) {
    assert(lab_eviction(false,1,0,0,1000,false,false)==1);
    assert(lab_eviction(true,0,1,1000,1000,true,true)==0);
    assert(lab_eviction(true,0,0,1000,1000,false,true)==3);
    assert(!lab_publish(1,1,true) && lab_publish(2,2,false));
}
