#ifndef LIB_DRV_BOXRUN_BOXRUN_H
#define LIB_DRV_BOXRUN_BOXRUN_H

#include <stdint.h>

enum {
    BOXRUN_OK = 0,
    BOXRUN_WRONG_CALL = 2,
    BOXRUN_NO_ANSWER = 3,
    BOXRUN_HALTED = 4,
    BOXRUN_NO_FOLDER = 5,
    BOXRUN_NO_PORTS = 6,
    BOXRUN_REFUSED = 16
};

__attribute__((warn_unused_result)) int32_t boxrun_main(int32_t count, char *const *words);

#endif
