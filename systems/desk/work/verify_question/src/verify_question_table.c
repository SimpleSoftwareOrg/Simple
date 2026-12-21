#include <stddef.h>

#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/verify_question/src/verify_question_internal.h"

static const char *const verify_question_yes_no[] = {"yes", "no"};
static const char *const verify_question_point[] = {"point"};
static const char *const verify_question_readback[] = {"present", "absent", "ambiguous"};
static const char *const verify_question_step[] = {"step"};

static const verify_question_face verify_question_faces[] = {
    [WORK_QID_SESSION_ALIVE] = {"session_alive", verify_question_yes_no, 2},
    [WORK_QID_NO_BLOCKER] = {"no_blocker", verify_question_yes_no, 2},
    [WORK_QID_SCREEN_MATCHES] = {"screen_matches", verify_question_yes_no, 2},
    [WORK_QID_LOCATE_CONTROL] = {"locate_control", verify_question_point, 1},
    [WORK_QID_PREVIEW_MATCHES] = {"preview_matches", verify_question_yes_no, 2},
    [WORK_QID_SUBMIT_READY] = {"submit_ready", verify_question_yes_no, 2},
    [WORK_QID_READBACK_OUTCOME] = {"readback_outcome", verify_question_readback, 3},
    [WORK_QID_CHOOSE_NEXT_STEP] = {"choose_next_step", verify_question_step, 1}
};

typedef struct verify_question_rule_row {
    uint8_t question_id;
    const char *sentence;
} verify_question_rule_row;

static const verify_question_rule_row verify_question_rules[] = {
    {WORK_QID_SESSION_ALIVE, "Answer the session_alive question with one JSON object {\"answer\":\"yes\"} or {\"answer\":\"no\"} and nothing else."},
    {WORK_QID_NO_BLOCKER, "Answer the no_blocker question with one JSON object {\"answer\":\"yes\"} or {\"answer\":\"no\"} and nothing else."},
    {WORK_QID_SCREEN_MATCHES, "Answer the screen_matches question with one JSON object {\"answer\":\"yes\"} or {\"answer\":\"no\"} and nothing else."},
    {WORK_QID_LOCATE_CONTROL, "Answer the locate_control question with one JSON object {\"answer\":\"point\",\"x\":<x>,\"y\":<y>} and nothing else."},
    {WORK_QID_PREVIEW_MATCHES, "Answer the preview_matches question with one JSON object {\"answer\":\"yes\"} or {\"answer\":\"no\"} and nothing else."},
    {WORK_QID_SUBMIT_READY, "Answer the submit_ready question with one JSON object {\"answer\":\"yes\"} or {\"answer\":\"no\"} and nothing else."},
    {WORK_QID_READBACK_OUTCOME, "Answer the readback_outcome question with one JSON object {\"answer\":\"present\"}, "
                               "{\"answer\":\"absent\"} or {\"answer\":\"ambiguous\"} and nothing else."},
    {WORK_QID_CHOOSE_NEXT_STEP, "Answer the choose_next_step question with one JSON object "
                               "{\"answer\":\"step\",\"id\":<id>} using only a listed step id and nothing else."}
};

typedef struct verify_question_field_row {
    uint8_t field_code;
    const char *field_name;
} verify_question_field_row;

static const verify_question_field_row verify_question_fields[] = {
    {WORK_FIELD_TITLE, "title"},
    {WORK_FIELD_SHORT_TEXT, "short_text"},
    {WORK_FIELD_BODY_TEXT, "body_text"},
    {WORK_FIELD_EVENT_DATE, "event_date"},
    {WORK_FIELD_EVENT_TIME, "event_time"},
    {WORK_FIELD_LINEUP, "lineup"},
    {WORK_FIELD_DRESS_CODE, "dress_code"},
    {WORK_FIELD_TICKET_NOTE, "ticket_note"},
    {WORK_FIELD_EVENT_URL, "event_url"},
    {WORK_FIELD_IMAGE_COUNT, "image_count"}
};

const verify_question_face *verify_question_face_of(uint8_t question_id) {
    if (question_id == WORK_QID_NONE || question_id > WORK_QID_MAX) return NULL;
    return &verify_question_faces[question_id];
}

const char *verify_question_rule_of(uint8_t question_id) {
    size_t count = sizeof verify_question_rules / sizeof verify_question_rules[0];
    for (size_t index = 0u; index < count; index++) {
        if (verify_question_rules[index].question_id == question_id) return verify_question_rules[index].sentence;
    }
    return NULL;
}

const char *verify_question_field_name(uint8_t field_code) {
    size_t count = sizeof verify_question_fields / sizeof verify_question_fields[0];
    for (size_t index = 0u; index < count; index++) {
        if (verify_question_fields[index].field_code == field_code) return verify_question_fields[index].field_name;
    }
    return NULL;
}
