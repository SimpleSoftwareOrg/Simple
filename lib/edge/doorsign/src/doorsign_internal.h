#ifndef LIB_EDGE_DOORSIGN_SRC_DOORSIGN_INTERNAL_H
#define LIB_EDGE_DOORSIGN_SRC_DOORSIGN_INTERNAL_H

#include "lib/edge/doorsign/doorsign.h"

typedef struct doorsign_job {
    const doorsign_setup *setup;
    const doortalk_request *request;
    doorsign_memory *memory;
    const acts_open *act;
    const passkeys_key *key;
    doortalk_open row;
} doorsign_job;

__attribute__((warn_unused_result)) bool doorsign_job_open(doorsign_job *job);
__attribute__((warn_unused_result)) bool doorsign_parts_read(doorsign_memory *memory, core_str_t body);
__attribute__((warn_unused_result)) doorsign_act doorsign_act_of(const acts_open *row);
void doorsign_write_question(doorsign_job *job, const doorsign_words *words);
void doorsign_write_agreed(doorsign_job *job);

#endif
