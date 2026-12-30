#ifndef LIB_FMT_BRIEFFORM_SRC_BRIEFFORM_INTERNAL_H
#define LIB_FMT_BRIEFFORM_SRC_BRIEFFORM_INTERNAL_H

#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/briefform/briefform.h"

typedef struct briefform_job {
    const char *name;
    const char *does;
    const char *form;
} briefform_job;

typedef struct briefform_duty {
    const char *begin;
    const char *add_rows;
    const char *each;
    const char *declare;
} briefform_duty;

typedef struct briefform_phrases {
    const char *common;
    const char *frame_begin;
    const char *frame_end;
    const char *goals;
    const char *wanted;
    const char *left_out;
    const char *remarks;
    const char *one_person;
    const char *screen;
    const char *paper_fault;
} briefform_phrases;

extern const briefform_phrases briefform_fixed;
extern const briefform_duty briefform_duties;

__attribute__((warn_unused_result)) const briefform_job *briefform_job_at(crewrole_job job);
__attribute__((warn_unused_result)) const char *briefform_kind_word(crewrole_paper paper);

__attribute__((warn_unused_result)) briefform_reason briefform_judge(const briefform_parts *parts);
__attribute__((warn_unused_result)) size_t briefform_render(core_buf_t *into, const briefform_parts *parts, const briefform_brief *shape);

void briefform_put_word(core_buf_t *into, const char *word);
void briefform_put_heading(core_buf_t *into, const char *title);
void briefform_put_own(core_buf_t *into, core_str_t words);
void briefform_put_frame(core_buf_t *into, core_str_t words);
void briefform_put_text(core_buf_t *into, const briefform_text *text);
void briefform_put_remarks(core_buf_t *into, const briefform_parts *parts, uint32_t given);
void briefform_put_rules(core_buf_t *into, const briefform_design *design);
void briefform_put_form(core_buf_t *into, const briefform_parts *parts);

#endif
