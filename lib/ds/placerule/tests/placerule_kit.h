#ifndef LIB_DS_PLACERULE_TESTS_PLACERULE_KIT_H
#define LIB_DS_PLACERULE_TESTS_PLACERULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"

placerule_machine kit_machine(void);
placerule_job kit_job(void);
placerule_reason kit_plain_fits(const placerule_machine *machine, const placerule_job *job);
bool kit_answer_holds(const placerule_question *question, placerule_answer answer);
bool kit_lowest_share_holds(const placerule_question *question, placerule_answer answer);

#endif
