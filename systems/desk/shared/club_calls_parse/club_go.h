#ifndef SYSTEMS_DESK_SHARED_CLUB_CALLS_PARSE_CLUB_GO_H
#define SYSTEMS_DESK_SHARED_CLUB_CALLS_PARSE_CLUB_GO_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"

enum { CLUB_GO_VERDICT_NONE = 0, CLUB_GO_VERDICT_GO = 1, CLUB_GO_VERDICT_STOP = 2 };
enum { CLUB_GO_BEFORE_OPEN = 1, CLUB_GO_BEFORE_CHANGE = 2, CLUB_GO_BEFORE_PUBLISH = 3, CLUB_GO_BEFORE_LEASE = 4 };
enum { CLUB_GO_ACCOUNT_MAX = 160, CLUB_GO_REASON_MAX = 512, CLUB_GO_CODE_MAX = 63 };
enum {
    CLUB_GO_SAME = 0, CLUB_GO_OTHER_QUESTION = 1, CLUB_GO_OTHER_JOB = 2, CLUB_GO_OTHER_CONTENT = 3, CLUB_GO_OTHER_TEXT = 4,
    CLUB_GO_OTHER_SITE = 5, CLUB_GO_OTHER_PLAYBOOK = 6, CLUB_GO_OTHER_FLAGS = 7, CLUB_GO_OTHER_ACCOUNT = 8
};

typedef struct club_go_answer {
    uint64_t lease_seq, question, lease_end_utc, site_id, flags, code;
    uint8_t job_id[CLUB_CALLS_ID_BYTES];
    uint8_t content_hash[CLUB_CALLS_HASH_BYTES], text_hash[CLUB_CALLS_HASH_BYTES], playbook_hash[CLUB_CALLS_HASH_BYTES];
    char account[CLUB_GO_ACCOUNT_MAX];
    uint8_t account_bytes, verdict, before;
    uint8_t reserved[5];
} club_go_answer;

bool club_go_account_ok(core_str_t account);
bool club_go_parse(const club_calls_inner_in *input, club_go_answer *answer);
uint8_t club_go_differs(const club_go_answer *answer, const club_go_answer *wanted);

#endif
