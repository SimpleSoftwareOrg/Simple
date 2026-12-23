#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_fields/pub_fields.h"

enum { FIELDS_CHANNEL = 3, FIELDS_CHANNEL_OVER = EDITORIAL_CHANNELS_MAX + 1, FIELDS_STATUS_OVER = EDITORIAL_HTTP_STATUS_MAX + 1 };

typedef struct due_row {
    editorial_pub_due event;
    publications_reason want;
} due_row;

typedef struct flight_row {
    editorial_pub_in_flight event;
    publications_reason want;
} flight_row;

typedef struct live_row {
    editorial_pub_live event;
    uint32_t tail_bytes;
    publications_reason want;
} live_row;

typedef struct failed_row {
    editorial_pub_failed event;
    uint32_t tail_bytes;
    publications_reason want;
} failed_row;

typedef struct unknown_row {
    editorial_pub_unknown event;
    publications_reason want;
} unknown_row;

typedef struct wait_row {
    editorial_pub_waits_person event;
    uint32_t tail_bytes;
    publications_reason want;
} wait_row;

static void t_due_fields_have_limits(ctest_t *test) {
    static const due_row ROWS[] = {
        {{.post_id = {1}, .revision = 1, .channel = 1, .mode = EDITORIAL_MODE_API}, PUB_REASON_OK},
        {{.post_id = {1}, .revision = 1, .channel = EDITORIAL_CHANNELS_MAX, .mode = EDITORIAL_MODE_DESK, .attempt = EDITORIAL_ATTEMPTS_MAX}, PUB_REASON_OK},
        {{.revision = 1, .channel = 1, .mode = EDITORIAL_MODE_API}, PUB_REASON_BAD_POST},
        {{.post_id = {1}, .channel = 1, .mode = EDITORIAL_MODE_API}, PUB_REASON_BAD_REVISION},
        {{.post_id = {1}, .revision = 1, .mode = EDITORIAL_MODE_API}, PUB_REASON_BAD_CHANNEL},
        {{.post_id = {1}, .revision = 1, .channel = FIELDS_CHANNEL_OVER, .mode = EDITORIAL_MODE_API}, PUB_REASON_BAD_CHANNEL},
        {{.post_id = {1}, .revision = 1, .channel = 1}, PUB_REASON_BAD_MODE},
        {{.post_id = {1}, .revision = 1, .channel = 1, .mode = EDITORIAL_MODE_DESK + 1}, PUB_REASON_BAD_MODE},
        {{.post_id = {1}, .revision = 1, .channel = 1, .mode = EDITORIAL_MODE_API, .attempt = EDITORIAL_ATTEMPTS_MAX + 1}, PUB_REASON_BAD_ATTEMPT},
    };
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; ++row) CHECK_EQ_U64(test, publications_check_due_fields(&ROWS[row].event), ROWS[row].want);
    CHECK_EQ_U64(test, publications_check_due_fields(NULL), PUB_REASON_BAD_ARG);
}

static void t_flight_fields_have_limits(ctest_t *test) {
    static const flight_row ROWS[] = {
        {{.channel = 1, .attempt = 1, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM}, PUB_REASON_OK},
        {{.channel = EDITORIAL_CHANNELS_MAX, .attempt = EDITORIAL_ATTEMPTS_MAX, .actor = EDITORIAL_FLIGHT_ACTOR_WORKER}, PUB_REASON_OK},
        {{.attempt = 1, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM}, PUB_REASON_BAD_CHANNEL},
        {{.channel = FIELDS_CHANNEL_OVER, .attempt = 1, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM}, PUB_REASON_BAD_CHANNEL},
        {{.channel = 1, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM}, PUB_REASON_BAD_ATTEMPT},
        {{.channel = 1, .attempt = EDITORIAL_ATTEMPTS_MAX + 1, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM}, PUB_REASON_BAD_ATTEMPT},
        {{.channel = 1, .attempt = 1}, PUB_REASON_BAD_ACTOR},
        {{.channel = 1, .attempt = 1, .actor = EDITORIAL_FLIGHT_ACTOR_WORKER + 1}, PUB_REASON_BAD_ACTOR},
    };
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; ++row) CHECK_EQ_U64(test, publications_check_flight_fields(&ROWS[row].event), ROWS[row].want);
    CHECK_EQ_U64(test, publications_check_flight_fields(NULL), PUB_REASON_BAD_ARG);
}

static void t_live_fields_have_limits(ctest_t *test) {
    static const live_row ROWS[] = {
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM}, 0, PUB_REASON_OK},
        {{.channel = EDITORIAL_CHANNELS_MAX, .actor = EDITORIAL_PUB_ACTOR_WORKER, .confirmed = 1, .remote_id_bytes = EDITORIAL_REMOTE_ID_MAX,
          .url_bytes = EDITORIAL_URL_MAX}, EDITORIAL_LIVE_TAIL_MAX, PUB_REASON_OK},
        {{.actor = EDITORIAL_PUB_ACTOR_SYSTEM}, 0, PUB_REASON_BAD_CHANNEL},
        {{.channel = FIELDS_CHANNEL_OVER, .actor = EDITORIAL_PUB_ACTOR_SYSTEM}, 0, PUB_REASON_BAD_CHANNEL},
        {{.channel = 1}, 0, PUB_REASON_BAD_ACTOR},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_WORKER + 1}, 0, PUB_REASON_BAD_ACTOR},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 2}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .reserved = {0, 0, 0, 0, 1}}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .remote_id_bytes = EDITORIAL_REMOTE_ID_MAX + 1}, EDITORIAL_REMOTE_ID_MAX + 1,
         PUB_REASON_TOO_LONG},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .url_bytes = EDITORIAL_URL_MAX + 1}, EDITORIAL_URL_MAX + 1, PUB_REASON_TOO_LONG},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .remote_id_bytes = 2, .url_bytes = 3}, 6, PUB_REASON_TOO_LONG},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .remote_id_bytes = 2, .url_bytes = 3}, 4, PUB_REASON_TOO_LONG},
    };
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; ++row)
        CHECK_EQ_U64(test, publications_check_live_fields(&ROWS[row].event, ROWS[row].tail_bytes), ROWS[row].want);
    CHECK_EQ_U64(test, publications_check_live_fields(NULL, 0), PUB_REASON_BAD_ARG);
}

static void t_failed_fields_have_limits(ctest_t *test) {
    static const failed_row ROWS[] = {
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM}, 0, PUB_REASON_OK},
        {{.channel = EDITORIAL_CHANNELS_MAX, .actor = EDITORIAL_PUB_ACTOR_WORKER, .retryable = 1, .http_status = EDITORIAL_HTTP_STATUS_MAX,
          .outcome = EDITORIAL_OUTCOME_MAX, .error_bytes = EDITORIAL_ERROR_MAX}, EDITORIAL_ERROR_MAX, PUB_REASON_OK},
        {{.actor = EDITORIAL_PUB_ACTOR_SYSTEM}, 0, PUB_REASON_BAD_CHANNEL},
        {{.channel = 1}, 0, PUB_REASON_BAD_ACTOR},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .http_status = FIELDS_STATUS_OVER}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .outcome = EDITORIAL_OUTCOME_MAX + 1}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .retryable = 2}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .reserved = {0, 0, 0, 1}}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .error_bytes = EDITORIAL_ERROR_MAX + 1}, EDITORIAL_ERROR_MAX + 1, PUB_REASON_TOO_LONG},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .error_bytes = 4}, 5, PUB_REASON_TOO_LONG},
        {{.channel = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .error_bytes = 4}, 3, PUB_REASON_TOO_LONG},
    };
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; ++row)
        CHECK_EQ_U64(test, publications_check_failed_fields(&ROWS[row].event, ROWS[row].tail_bytes), ROWS[row].want);
    CHECK_EQ_U64(test, publications_check_failed_fields(NULL, 0), PUB_REASON_BAD_ARG);
}

static void t_unknown_fields_have_limits(ctest_t *test) {
    static const unknown_row ROWS[] = {
        {{.channel = 1, .reason = EDITORIAL_UNKNOWN_RESTART}, PUB_REASON_OK},
        {{.channel = EDITORIAL_CHANNELS_MAX, .reason = EDITORIAL_UNKNOWN_LEASE_EXPIRED, .http_status = EDITORIAL_HTTP_STATUS_MAX,
          .checks_done = EDITORIAL_CHECKS_MAX}, PUB_REASON_OK},
        {{.reason = EDITORIAL_UNKNOWN_RESTART}, PUB_REASON_BAD_CHANNEL},
        {{.channel = FIELDS_CHANNEL_OVER, .reason = EDITORIAL_UNKNOWN_RESTART}, PUB_REASON_BAD_CHANNEL},
        {{.channel = 1, .reason = EDITORIAL_UNKNOWN_LOST, .http_status = FIELDS_STATUS_OVER}, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .reason = EDITORIAL_UNKNOWN_LOST, .checks_done = EDITORIAL_CHECKS_MAX + 1}, PUB_REASON_BAD_FIELD},
        {{.channel = 1}, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .reason = EDITORIAL_UNKNOWN_LEASE_EXPIRED + 1}, PUB_REASON_BAD_FIELD},
        {{.channel = 1, .reason = EDITORIAL_UNKNOWN_LOST, .reserved = {0, 0, 1}}, PUB_REASON_BAD_FIELD},
    };
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; ++row) CHECK_EQ_U64(test, publications_check_unknown_fields(&ROWS[row].event), ROWS[row].want);
    CHECK_EQ_U64(test, publications_check_unknown_fields(NULL), PUB_REASON_BAD_ARG);
}

static void t_wait_fields_have_limits(ctest_t *test) {
    static const wait_row ROWS[] = {
        {{.channel = 1, .reason = EDITORIAL_WAIT_MANUAL}, 0, PUB_REASON_OK},
        {{.channel = EDITORIAL_CHANNELS_MAX, .reason = EDITORIAL_WAIT_DESK_CONTENT, .note_bytes = EDITORIAL_NOTE_MAX}, EDITORIAL_NOTE_MAX, PUB_REASON_OK},
        {{.reason = EDITORIAL_WAIT_MANUAL}, 0, PUB_REASON_BAD_CHANNEL},
        {{.channel = FIELDS_CHANNEL_OVER, .reason = EDITORIAL_WAIT_MANUAL}, 0, PUB_REASON_BAD_CHANNEL},
        {{.channel = FIELDS_CHANNEL}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = FIELDS_CHANNEL, .reason = EDITORIAL_WAIT_DESK_CONTENT + 1}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = FIELDS_CHANNEL, .reason = EDITORIAL_WAIT_MANUAL, .reserved = {0, 0, 0, 1}}, 0, PUB_REASON_BAD_FIELD},
        {{.channel = FIELDS_CHANNEL, .reason = EDITORIAL_WAIT_MANUAL, .note_bytes = EDITORIAL_NOTE_MAX + 1}, EDITORIAL_NOTE_MAX + 1, PUB_REASON_TOO_LONG},
        {{.channel = FIELDS_CHANNEL, .reason = EDITORIAL_WAIT_MANUAL, .note_bytes = 4}, 3, PUB_REASON_TOO_LONG},
        {{.channel = FIELDS_CHANNEL, .reason = EDITORIAL_WAIT_MANUAL, .note_bytes = 4}, 5, PUB_REASON_TOO_LONG},
    };
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; ++row)
        CHECK_EQ_U64(test, publications_check_wait_fields(&ROWS[row].event, ROWS[row].tail_bytes), ROWS[row].want);
    CHECK_EQ_U64(test, publications_check_wait_fields(NULL, 0), PUB_REASON_BAD_ARG);
}

CTEST_SUITE("pub_fields",
            {"due_fields_have_limits", t_due_fields_have_limits},
            {"flight_fields_have_limits", t_flight_fields_have_limits},
            {"live_fields_have_limits", t_live_fields_have_limits},
            {"failed_fields_have_limits", t_failed_fields_have_limits},
            {"unknown_fields_have_limits", t_unknown_fields_have_limits},
            {"wait_fields_have_limits", t_wait_fields_have_limits})
