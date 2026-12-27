#include "apps/factory/projects/projects_setting.h"

#include <string.h>

#include "apps/factory/projects/projects_event.h"

_Static_assert(PROJECT_SET_BYTES + PROJECT_NAME_MOST + PROJECT_REPOSITORY_MOST + PROJECT_BRANCH_MOST + PROJECT_LABEL_MOST <=
                   ROOT_SETTING_BYTES,
               "the event of a project fits a setting");

uint8_t projects_setting(const projects_list *list, uint32_t place, root_setting_job *job) {
    static projects_event event;
    core_buf_t why;
    projects_verdict verdict;
    projects_ask ask = {.list = list, .book = job->state, .place = place, .reserved = 0};
    if (job->state == NULL) return ROOT_SETTING_SAME;
    if (!core_buf_init(&why, job->problem, job->problem_bytes)) return ROOT_SETTING_REFUSED;
    verdict = projects_event_at(&ask, &event, &why);
    if (verdict == PROJECTS_SAME) return ROOT_SETTING_SAME;
    if (verdict == PROJECTS_REFUSED || job->capacity < PROJECT_SET_BYTES + event.tail_bytes) return ROOT_SETTING_REFUSED;
    memcpy(job->payload, &event.facts, PROJECT_SET_BYTES);
    memcpy(job->payload + PROJECT_SET_BYTES, event.tail, event.tail_bytes);
    job->length = PROJECT_SET_BYTES + event.tail_bytes;
    return ROOT_SETTING_POST;
}
