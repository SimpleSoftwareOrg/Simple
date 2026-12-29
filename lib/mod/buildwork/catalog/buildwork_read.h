#ifndef LIB_MOD_BUILDWORK_CATALOG_BUILDWORK_READ_H
#define LIB_MOD_BUILDWORK_CATALOG_BUILDWORK_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { BUILDWORK_NOT_KNOWN = 0 };

typedef enum buildwork_code {
    BUILDWORK_CODE_VERDICT = 0,
    BUILDWORK_CODE_REASON,
    BUILDWORK_CODE_LEVEL,
    BUILDWORK_CODE_CLASS,
    BUILDWORK_CODE_MADE,
    BUILDWORK_CODE_FAULT,
    BUILDWORK_CODE_KIND,
    BUILDWORK_CODE_USE,
    BUILDWORK_CODE_WHY,
    BUILDWORK_CODE_STATUS,
    BUILDWORK_CODES
} buildwork_code;

__attribute__((warn_unused_result)) bool buildwork_code_known(buildwork_code code, uint8_t value);
__attribute__((warn_unused_result)) uint8_t buildwork_verdict_shown(const buildwork_answered *answered);

__attribute__((warn_unused_result)) bool buildwork_check_number(core_str_t project, core_str_t name, uint64_t *check);
__attribute__((warn_unused_result)) bool buildwork_work_number(core_str_t question, core_buf_t *scratch, uint64_t *work);
void buildwork_count_reds(buildwork_answered *answered, uint32_t red, uint32_t named);
__attribute__((warn_unused_result)) bool buildwork_text_fits(const buildwork_asked *asked, core_str_t question, core_buf_t *scratch);

__attribute__((warn_unused_result)) bool buildwork_asked_sound(const buildwork_asked *asked);
__attribute__((warn_unused_result)) bool buildwork_joined_sound(const buildwork_joined *joined);
__attribute__((warn_unused_result)) bool buildwork_answered_sound(const buildwork_answered *answered, ev_bytes reds);
__attribute__((warn_unused_result)) bool buildwork_cancelled_sound(const buildwork_cancelled *cancelled);
__attribute__((warn_unused_result)) bool buildwork_told_sound(const buildwork_told *told);
__attribute__((warn_unused_result)) bool buildwork_withdrawn_sound(const buildwork_withdrawn *withdrawn, uint64_t number);
__attribute__((warn_unused_result)) bool buildwork_proof_asked_sound(const buildwork_proof_asked *proof, ev_bytes rows);
__attribute__((warn_unused_result)) bool buildwork_proof_answered_sound(const buildwork_proof_answered *answered);
__attribute__((warn_unused_result)) bool buildwork_night_judged_sound(const buildwork_night_judged *night);
__attribute__((warn_unused_result)) bool buildwork_returned_sound(const buildwork_returned *returned);
__attribute__((warn_unused_result)) bool buildwork_list_taken_sound(const buildwork_list_taken *taken);

#endif
