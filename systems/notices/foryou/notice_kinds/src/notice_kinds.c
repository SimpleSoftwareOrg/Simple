#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

#include <string.h>

#include "systems/notices/foryou/notice_kinds/src/notice_kinds_internal.h"

static const uint32_t known_facts = NOTICERULE_FACT_NO_UNDO | NOTICERULE_FACT_USERS_HURT | NOTICERULE_FACT_STANDSTILL;

static bool text_in_range(const char *text, size_t most) {
    if (text == NULL) return false;
    size_t length = strlen(text);
    return length > 0 && length <= most;
}

static bool rule_fields_ok(const notice_kind_row *row) {
    bool step_good = row->rule.first >= NOTICERULE_STEP_AGENT && row->rule.first <= NOTICERULE_STEP_PERSON;
    bool action_good = row->rule.action >= NOTICERULE_ACTION_NONE && row->rule.action <= NOTICERULE_ACTION_LOOK;
    bool claim_good = (row->rule.may_claim & ~known_facts) == 0;
    bool way_good = row->rule.answer == NOTICERULE_WAY_OWN || row->rule.answer == NOTICERULE_WAY_TOUCH;
    return step_good && action_good && claim_good && way_good;
}

static bool answers_ok(const notice_kind_answers *answers) {
    if (answers->count > NOTICE_CHOICES_MOST) return false;
    for (uint32_t index = 0; index < NOTICE_CHOICES_MOST; index++) {
        bool needed = index < answers->count;
        bool present = answers->words[index] != NULL;
        if (needed != present) return false;
        if (needed && strlen(answers->words[index]) == 0) return false;
    }
    return true;
}

static bool steps_match(noticerule_step first, noticeladder_step lead) {
    static const noticeladder_step ladder_of[] = {
        [NOTICERULE_STEP_AGENT] = NOTICELADDER_AGENT,
        [NOTICERULE_STEP_LEAD] = NOTICELADDER_LEAD,
        [NOTICERULE_STEP_OWNERS] = NOTICELADDER_OWNERS,
        [NOTICERULE_STEP_PERSON] = NOTICELADDER_PERSON,
    };
    if (first < NOTICERULE_STEP_AGENT || first > NOTICERULE_STEP_PERSON) return false;
    return ladder_of[first] == lead;
}

static bool placement_ok(const notice_kind_row *row) {
    bool open_good = row->opens <= NOTICE_KINDS_OPEN_APPLICATION;
    bool door_good = row->door <= NOTICE_KINDS_DOOR_REQUEST;
    bool section_good = row->section >= NOTICE_SECTION_NEEDS_YOU && row->section <= NOTICE_SECTION_PLAN;
    return open_good && door_good && section_good;
}

static bool proposal_ok(const notice_kind_row *row) {
    if (!row->may_propose) return true;
    return row->has_end && row->door == NOTICE_KINDS_DOOR_NOTICE;
}

static bool action_matches_door(const notice_kind_row *row) {
    if (row->rule.action != NOTICERULE_ACTION_NONE) return true;
    return row->door == NOTICE_KINDS_DOOR_NONE && row->rule.may_claim == 0;
}

static bool door_and_proposal_ok(const notice_kind_row *row) {
    if (!placement_ok(row) || !proposal_ok(row) || !action_matches_door(row)) return false;
    if (row->door == NOTICE_KINDS_DOOR_NONE && row->answers.count != 0) return false;
    if (row->door == NOTICE_KINDS_DOOR_NOTICE && row->answers.count == 0) return false;
    return true;
}

bool notice_kinds_row_ok(const notice_kind_row *row) {
    if (row == NULL || row->number == 0) return false;
    if (row->name == NULL || strlen(row->name) == 0) return false;
    if (!rule_fields_ok(row) || !noticeladder_row_ok(&row->ladder)) return false;
    if (!steps_match(row->rule.first, row->ladder.steps[0])) return false;
    if (!answers_ok(&row->answers) || !door_and_proposal_ok(row)) return false;
    return text_in_range(row->silence, NOTICE_KINDS_SILENCE_MOST);
}

const notice_kind_row *notice_kinds_by_number(uint16_t number) {
    if (number == 0) return NULL;
    for (size_t index = 0; index < NOTICE_KINDS_COUNT; index++) {
        if (notice_kinds_rows[index].number == number) return &notice_kinds_rows[index];
    }
    return NULL;
}

const notice_kind_row *notice_kinds_all(size_t *count) {
    if (count != NULL) *count = NOTICE_KINDS_COUNT;
    return notice_kinds_rows;
}
