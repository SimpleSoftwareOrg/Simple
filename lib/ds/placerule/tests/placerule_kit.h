#ifndef LIB_DS_PLACERULE_TESTS_PLACERULE_KIT_H
#define LIB_DS_PLACERULE_TESTS_PLACERULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"

__attribute__((warn_unused_result)) placerule_machine kit_machine(void);
__attribute__((warn_unused_result)) placerule_job placerule_kit_job(void);
__attribute__((warn_unused_result)) placerule_reason kit_plain_fits(const placerule_machine *machine, const placerule_job *job);
__attribute__((warn_unused_result)) bool kit_answer_holds(const placerule_question *question, placerule_answer answer);
__attribute__((warn_unused_result)) bool kit_lowest_share_holds(const placerule_question *question, placerule_answer answer);

#endif
