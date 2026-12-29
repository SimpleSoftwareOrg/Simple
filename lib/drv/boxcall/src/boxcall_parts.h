#ifndef LIB_DRV_BOXCALL_SRC_BOXCALL_PARTS_H
#define LIB_DRV_BOXCALL_SRC_BOXCALL_PARTS_H

#include "lib/drv/boxcall/boxcall.h"

typedef enum boxcall_fact { BOXCALL_NO = 0, BOXCALL_YES, BOXCALL_UNSURE } boxcall_fact;

__attribute__((warn_unused_result)) boxcall_fact boxcall_take(boxcall *call, const attemptfile_key *key);
void boxcall_release(const boxcall *call);
__attribute__((warn_unused_result)) boxcall_fact boxcall_is_closed(boxcall *call, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxcall_fact boxcall_started(boxcall *call, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxcall_fact boxcall_ended(boxcall *call, const attemptfile_key *key, attemptfile_end *end);

#endif
