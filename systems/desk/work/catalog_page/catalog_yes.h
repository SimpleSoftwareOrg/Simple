#ifndef SYSTEMS_DESK_WORK_CATALOG_PAGE_CATALOG_YES_H
#define SYSTEMS_DESK_WORK_CATALOG_PAGE_CATALOG_YES_H

#include <stddef.h>
#include <stdint.h>

#include "systems/desk/work/catalog_page/catalog_page.h"

enum {
    WORK_RUN_YES_SET = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 96,
    WORK_YES_WANTED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 97,
    WORK_YES_ANSWERED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 98,
    WORK_CLUB_WAY_SET = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 99,
    WORK_CLUB_TERMS = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 100,
    WORK_CLUB_QUESTION = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 101,
    WORK_CLUB_ANSWER = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 102
};

enum {
    WORK_RUN_YES_SET_BYTES = 152, WORK_YES_WANTED_BYTES = 112, WORK_YES_ANSWERED_BYTES = 40,
    WORK_CLUB_WAY_SET_BYTES = 8, WORK_CLUB_TERMS_BYTES = 88
};

enum { WORK_YES_HOST_MOST_S = 3600, WORK_YES_CODE_MAX = 63, WORK_CLUB_WAY_ON = 1 };

enum {
    WORK_YES_BEFORE_OPEN = 1,
    WORK_YES_BEFORE_CHANGE = 2,
    WORK_YES_BEFORE_PUBLISH = 3,
    WORK_YES_BEFORE_LEASE = 4,
    WORK_YES_BEFORE_MAX = 4
};

enum {
    WORK_YES_WHY_NONE = 0,
    WORK_YES_WHY_NO_ANSWER = 1,
    WORK_YES_WHY_UNUSABLE = 2,
    WORK_YES_WHY_OTHER_QUESTION = 3,
    WORK_YES_WHY_OTHER_JOB = 4,
    WORK_YES_WHY_OTHER_CONTENT = 5,
    WORK_YES_WHY_OTHER_TEXT = 6,
    WORK_YES_WHY_OTHER_SITE = 7,
    WORK_YES_WHY_OTHER_PLAYBOOK = 8,
    WORK_YES_WHY_OTHER_FLAGS = 9,
    WORK_YES_WHY_OTHER_ACCOUNT = 10,
    WORK_YES_WHY_CLUB_STOPS = 11,
    WORK_YES_WHY_LEASE_LOST = 12,
    WORK_YES_WHY_NOT_ALLOWED = 13,
    WORK_YES_WHY_NOT_GIVEN = 14,
    WORK_YES_WHY_OVER = 15,
    WORK_YES_WHY_USED = 16,
    WORK_YES_WHY_TAKEN_BACK = 17,
    WORK_YES_WHY_OTHER_PLAN = 18,
    WORK_YES_WHY_RESTART = 19,
    WORK_YES_WHY_SWITCHED_OFF = 20,
    WORK_YES_WHY_OLD_CLUB = 21,
    WORK_YES_WHY_MAX = 21
};

typedef struct work_run_yes_set {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint8_t text_hash[WORK_HASH_BYTES];
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t given_time_us;
    int64_t end_time_us;
    uint32_t person_id;
    uint8_t given;
    uint8_t sender;
    uint8_t reserved[2];
} work_run_yes_set;

typedef struct work_yes_wanted {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint8_t text_hash[WORK_HASH_BYTES];
    uint64_t request_num;
    uint32_t run_id;
    uint16_t site_id;
    uint8_t before;
    uint8_t reserved;
} work_yes_wanted;

typedef struct work_yes_answered {
    uint64_t request_num;
    int64_t asked_time_us;
    int64_t end_time_us;
    uint32_t run_id;
    uint32_t waited_s;
    uint8_t before;
    uint8_t yes;
    uint8_t why;
    uint8_t code;
    uint8_t sender;
    uint8_t reserved[3];
} work_yes_answered;

typedef struct work_club_way_set {
    uint32_t person_id;
    uint8_t way;
    uint8_t reserved[3];
} work_club_way_set;

typedef struct work_club_terms {
    uint8_t job_id[WORK_JOB_ID_BYTES];
    uint8_t text_hash[WORK_HASH_BYTES];
    uint8_t account_hash[WORK_HASH_BYTES];
    uint64_t lease_seq;
} work_club_terms;

_Static_assert(sizeof(work_club_way_set) == WORK_CLUB_WAY_SET_BYTES, "club_way_set keeps its size");
_Static_assert(offsetof(work_club_way_set, way) == 4, "club_way_set.way at 4");
_Static_assert(sizeof(work_club_terms) == WORK_CLUB_TERMS_BYTES, "club_terms keeps its size");
_Static_assert(offsetof(work_club_terms, text_hash) == 16, "club_terms.text_hash at 16");
_Static_assert(offsetof(work_club_terms, account_hash) == 48, "club_terms.account_hash at 48");
_Static_assert(offsetof(work_club_terms, lease_seq) == 80, "club_terms.lease_seq at 80");
_Static_assert(sizeof(work_run_yes_set) == WORK_RUN_YES_SET_BYTES, "run_yes_set keeps its size");
_Static_assert(offsetof(work_run_yes_set, plan_hash) == 0, "run_yes_set.plan_hash at 0");
_Static_assert(offsetof(work_run_yes_set, site_hash) == 32, "run_yes_set.site_hash at 32");
_Static_assert(offsetof(work_run_yes_set, text_hash) == 64, "run_yes_set.text_hash at 64");
_Static_assert(offsetof(work_run_yes_set, site_key) == 96, "run_yes_set.site_key at 96");
_Static_assert(offsetof(work_run_yes_set, given_time_us) == 128, "run_yes_set.given_time_us at 128");
_Static_assert(offsetof(work_run_yes_set, end_time_us) == 136, "run_yes_set.end_time_us at 136");
_Static_assert(offsetof(work_run_yes_set, person_id) == 144, "run_yes_set.person_id at 144");
_Static_assert(offsetof(work_run_yes_set, given) == 148, "run_yes_set.given at 148");
_Static_assert(offsetof(work_run_yes_set, sender) == 149, "run_yes_set.sender at 149");
_Static_assert(sizeof(work_yes_wanted) == WORK_YES_WANTED_BYTES, "yes_wanted keeps its size");
_Static_assert(offsetof(work_yes_wanted, site_hash) == 32, "yes_wanted.site_hash at 32");
_Static_assert(offsetof(work_yes_wanted, text_hash) == 64, "yes_wanted.text_hash at 64");
_Static_assert(offsetof(work_yes_wanted, request_num) == 96, "yes_wanted.request_num at 96");
_Static_assert(offsetof(work_yes_wanted, run_id) == 104, "yes_wanted.run_id at 104");
_Static_assert(offsetof(work_yes_wanted, site_id) == 108, "yes_wanted.site_id at 108");
_Static_assert(offsetof(work_yes_wanted, before) == 110, "yes_wanted.before at 110");
_Static_assert(sizeof(work_yes_answered) == WORK_YES_ANSWERED_BYTES, "yes_answered keeps its size");
_Static_assert(offsetof(work_yes_answered, asked_time_us) == 8, "yes_answered.asked_time_us at 8");
_Static_assert(offsetof(work_yes_answered, end_time_us) == 16, "yes_answered.end_time_us at 16");
_Static_assert(offsetof(work_yes_answered, run_id) == 24, "yes_answered.run_id at 24");
_Static_assert(offsetof(work_yes_answered, waited_s) == 28, "yes_answered.waited_s at 28");
_Static_assert(offsetof(work_yes_answered, before) == 32, "yes_answered.before at 32");
_Static_assert(offsetof(work_yes_answered, yes) == 33, "yes_answered.yes at 33");
_Static_assert(offsetof(work_yes_answered, why) == 34, "yes_answered.why at 34");
_Static_assert(offsetof(work_yes_answered, code) == 35, "yes_answered.code at 35");
_Static_assert(offsetof(work_yes_answered, sender) == 36, "yes_answered.sender at 36");

#endif
