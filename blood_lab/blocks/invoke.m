#import <Foundation/Foundation.h>
uint64_t lab_call(uint64_t (^b)(uint64_t)) { return b(40); }
