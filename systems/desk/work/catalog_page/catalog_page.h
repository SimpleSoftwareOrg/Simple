#ifndef SYSTEMS_DESK_WORK_CATALOG_PAGE_CATALOG_PAGE_H
#define SYSTEMS_DESK_WORK_CATALOG_PAGE_CATALOG_PAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog_records/catalog_records.h"

enum {
    WORK_PAGE_SCOPE = 2,
    WORK_PAGE_PLAN_LOADED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 85,
    WORK_PAGE_RUN_STARTED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 86,
    WORK_PAGE_MOVED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 87,
    WORK_PAGE_ASKED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 88,
    WORK_PAGE_ANSWERED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 89,
    WORK_PAGE_STOPPED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 90,
    WORK_SITE_LOOKING_SET = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 91,
    WORK_PAGE_RELEASE_WANTED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 92,
    WORK_PAGE_RELEASED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 93,
    WORK_PAGE_LINK_WANTED = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 94,
    WORK_PAGE_LINK_WRITTEN = WORK_PAGE_SCOPE * EV_SCOPE_KINDS + 95
};

enum {
    WORK_PAGE_PLAN_LOADED_BYTES = 88,
    WORK_PAGE_STEP_BYTES = 8,
    WORK_PAGE_STEPS_MAX = 64,
    WORK_PAGE_STEPS_TAIL_MAX = 512,
    WORK_PAGE_SCREENS_MAX = 16,
    WORK_PAGE_CONTROLS_MAX = 64,
    WORK_PAGE_WAIT_MAX_MS = 30000,
    WORK_PAGE_PARTS_MAX = 8,
    WORK_PAGE_PART_CONTROLS = 8,
    WORK_PAGE_RUN_STARTED_BYTES = 72,
    WORK_PAGE_MOVED_BYTES = 8,
    WORK_PAGE_ASKED_BYTES = 88,
    WORK_PAGE_STOPPED_BYTES = 24,
    WORK_SITE_LOOKING_SET_BYTES = 80,
    WORK_PAGE_RELEASE_WANTED_BYTES = 16,
    WORK_PAGE_RELEASED_BYTES = 16,
    WORK_PAGE_LINK_WANTED_BYTES = 80,
    WORK_PAGE_LINK_WRITTEN_BYTES = 16
};

enum {
    WORK_PAGE_LINK_GOOD = 1,
    WORK_PAGE_LINK_OTHER_PLAN = 2,
    WORK_PAGE_LINK_HOST_NOT_LISTED = 3,
    WORK_PAGE_LINK_CANNOT_WRITE = 4,
    WORK_PAGE_LINK_MAX = 4
};

enum {
    WORK_PAGE_ASKED_AT = 1,
    WORK_PAGE_ASKED_START_PAGE = 2,
    WORK_PAGE_ASKED_FLAGS = 3
};

enum {
    WORK_SENT_BY_HOST = 1,
    WORK_SENT_BY_CLUB = 2,
    WORK_SENT_BY_MAX = 2
};

enum {
    WORK_PAGE_JOB_CREATE = 1,
    WORK_PAGE_JOB_CHANGE = 2,
    WORK_PAGE_JOB_DELETE = 3,
    WORK_PAGE_JOB_CHECK_LIVE = 4,
    WORK_PAGE_JOB_CHECK_SIGNED_IN = 5,
    WORK_PAGE_JOB_PREPARE = 6,
    WORK_PAGE_JOB_SUBMIT = 7,
    WORK_PAGE_JOB_MAX = 7
};

enum {
    WORK_PAGE_STEP_OPEN = 1,
    WORK_PAGE_STEP_CLICK = 2,
    WORK_PAGE_STEP_TYPE = 3,
    WORK_PAGE_STEP_SELECT = 4,
    WORK_PAGE_STEP_CHECK = 5,
    WORK_PAGE_STEP_UPLOAD = 6,
    WORK_PAGE_STEP_KEY = 7,
    WORK_PAGE_STEP_SCROLL = 8,
    WORK_PAGE_STEP_WAIT = 9,
    WORK_PAGE_STEP_MAX = 9
};

enum {
    WORK_PAGE_STATE_IDLE = 0,
    WORK_PAGE_STATE_LOADING = 1,
    WORK_PAGE_STATE_LOAD_PAUSE = 2,
    WORK_PAGE_STATE_LOOK_PAUSE = 3,
    WORK_PAGE_STATE_LOOK = 4,
    WORK_PAGE_STATE_RELEASE_FIRST = 5,
    WORK_PAGE_STATE_FIND = 6,
    WORK_PAGE_STATE_SPOT = 9,
    WORK_PAGE_STATE_SPOT_PAUSE = 10,
    WORK_PAGE_STATE_SPOT_AGAIN = 11,
    WORK_PAGE_STATE_CLICK = 12,
    WORK_PAGE_STATE_LINK = 45,
    WORK_PAGE_STATE_START_PAGE = 46,
    WORK_PAGE_STATE_START_PAUSE = 47,
    WORK_PAGE_STATE_START_FIND = 48,
    WORK_PAGE_STATE_START_LOOK = 49,
    WORK_PAGE_STATE_RELEASES = 50,
    WORK_PAGE_STATE_START_LOOK_PAUSE = 58,
    WORK_PAGE_STATE_START_LOOK_AGAIN = 59,
    WORK_PAGE_STATE_START_CLICK = 60,
    WORK_PAGE_STATE_MAY_OPEN = 61,
    WORK_PAGE_STATE_MAY_CHANGE = 62,
    WORK_PAGE_STATE_MOST = 63
};

enum {
    WORK_PAGE_WHY_ANSWER = 1,
    WORK_PAGE_WHY_ANSWER_NUMBER = 2,
    WORK_PAGE_WHY_NO_ANSWER = 3,
    WORK_PAGE_WHY_NOT_THERE = 4,
    WORK_PAGE_WHY_STOP_WANTED = 5,
    WORK_PAGE_WHY_PERSON = 6,
    WORK_PAGE_WHY_RESTART = 7,
    WORK_PAGE_WHY_DESCRIPTION = 8,
    WORK_PAGE_WHY_MONITOR_DOWN = 9,
    WORK_PAGE_WHY_GUEST_GONE = 10,
    WORK_PAGE_WHY_NOT_TAKEN = 11,
    WORK_PAGE_WHY_JOB = 13,
    WORK_PAGE_WHY_LINK = 14,
    WORK_PAGE_WHY_MOVED = 15,
    WORK_PAGE_WHY_MOST = 63
};

typedef struct work_page_step {
    uint32_t wait_ms;
    uint8_t kind;
    uint8_t screen;
    uint8_t control;
    uint8_t field;
} work_page_step;

typedef struct work_page_plan_loaded {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint8_t screen_controls[WORK_PAGE_SCREENS_MAX];
    uint16_t step_count;
    uint8_t screen_count;
    uint8_t job;
    uint8_t own_test;
    uint8_t reserved[3];
} work_page_plan_loaded;

typedef struct work_page_run_started {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint32_t run_id;
    uint16_t site_id;
    uint16_t step_count;
} work_page_run_started;

typedef struct work_page_moved {
    uint32_t run_id;
    uint16_t step_index;
    uint8_t state;
    uint8_t part;
} work_page_moved;

typedef struct work_page_asked {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint64_t request_num;
    uint32_t run_id;
    uint16_t step_index;
    uint8_t question;
    uint8_t screen;
    uint8_t part;
    uint8_t state;
    uint8_t flags;
    uint8_t reserved;
    uint16_t at_x;
    uint16_t at_y;
} work_page_asked;

typedef struct work_page_stopped {
    uint32_t run_id;
    uint32_t first_diff;
    uint16_t step_index;
    uint8_t state;
    uint8_t why;
    uint8_t outcome;
    uint8_t question;
    uint8_t screen;
    uint8_t part;
    uint64_t request_num;
} work_page_stopped;

typedef struct work_site_looking_set {
    uint8_t site_key[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    int64_t changed_time_us;
    uint32_t person_id;
    uint8_t released;
    uint8_t sender;
    uint8_t reserved[2];
} work_site_looking_set;

typedef struct work_page_release_wanted {
    uint64_t request_num;
    uint32_t run_id;
    uint8_t state;
    uint8_t reserved[3];
} work_page_release_wanted;

typedef struct work_page_released {
    uint64_t request_num;
    uint32_t run_id;
    uint8_t reserved[4];
} work_page_released;

typedef struct work_page_link_wanted {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    uint64_t request_num;
    uint32_t run_id;
    uint8_t reserved[4];
} work_page_link_wanted;

typedef struct work_page_link_written {
    uint64_t request_num;
    uint32_t run_id;
    uint8_t answer;
    uint8_t reserved[3];
} work_page_link_written;

_Static_assert(sizeof(work_page_step) == WORK_PAGE_STEP_BYTES, "page_step is 8 bytes");
_Static_assert(offsetof(work_page_step, kind) == 4, "page_step.kind at 4");
_Static_assert(offsetof(work_page_step, screen) == 5, "page_step.screen at 5");
_Static_assert(offsetof(work_page_step, control) == 6, "page_step.control at 6");
_Static_assert(offsetof(work_page_step, field) == 7, "page_step.field at 7");
_Static_assert(sizeof(work_page_plan_loaded) == WORK_PAGE_PLAN_LOADED_BYTES, "page_plan_loaded is 88 bytes");
_Static_assert(offsetof(work_page_plan_loaded, site_hash) == 32, "page_plan_loaded.site_hash at 32");
_Static_assert(offsetof(work_page_plan_loaded, screen_controls) == 64, "page_plan_loaded.screen_controls at 64");
_Static_assert(offsetof(work_page_plan_loaded, step_count) == 80, "page_plan_loaded.step_count at 80");
_Static_assert(offsetof(work_page_plan_loaded, screen_count) == 82, "page_plan_loaded.screen_count at 82");
_Static_assert(offsetof(work_page_plan_loaded, job) == 83, "page_plan_loaded.job at 83");
_Static_assert(offsetof(work_page_plan_loaded, own_test) == 84, "page_plan_loaded.own_test at 84");
_Static_assert(sizeof(work_page_run_started) == WORK_PAGE_RUN_STARTED_BYTES, "page_run_started is 72 bytes");
_Static_assert(offsetof(work_page_run_started, site_hash) == 32, "page_run_started.site_hash at 32");
_Static_assert(offsetof(work_page_run_started, run_id) == 64, "page_run_started.run_id at 64");
_Static_assert(offsetof(work_page_run_started, site_id) == 68, "page_run_started.site_id at 68");
_Static_assert(offsetof(work_page_run_started, step_count) == 70, "page_run_started.step_count at 70");
_Static_assert(sizeof(work_page_moved) == WORK_PAGE_MOVED_BYTES, "page_moved is 8 bytes");
_Static_assert(offsetof(work_page_moved, step_index) == 4, "page_moved.step_index at 4");
_Static_assert(offsetof(work_page_moved, state) == 6, "page_moved.state at 6");
_Static_assert(offsetof(work_page_moved, part) == 7, "page_moved.part at 7");
_Static_assert(sizeof(work_page_asked) == WORK_PAGE_ASKED_BYTES, "page_asked is 88 bytes");
_Static_assert(offsetof(work_page_asked, site_hash) == 32, "page_asked.site_hash at 32");
_Static_assert(offsetof(work_page_asked, request_num) == 64, "page_asked.request_num at 64");
_Static_assert(offsetof(work_page_asked, run_id) == 72, "page_asked.run_id at 72");
_Static_assert(offsetof(work_page_asked, step_index) == 76, "page_asked.step_index at 76");
_Static_assert(offsetof(work_page_asked, question) == 78, "page_asked.question at 78");
_Static_assert(offsetof(work_page_asked, screen) == 79, "page_asked.screen at 79");
_Static_assert(offsetof(work_page_asked, part) == 80, "page_asked.part at 80");
_Static_assert(offsetof(work_page_asked, state) == 81, "page_asked.state at 81");
_Static_assert(offsetof(work_page_asked, flags) == 82, "page_asked.flags at 82");
_Static_assert(offsetof(work_page_asked, at_x) == 84, "page_asked.at_x at 84");
_Static_assert(offsetof(work_page_asked, at_y) == 86, "page_asked.at_y at 86");
_Static_assert(sizeof(work_page_stopped) == WORK_PAGE_STOPPED_BYTES, "page_stopped is 24 bytes");
_Static_assert(offsetof(work_page_stopped, first_diff) == 4, "page_stopped.first_diff at 4");
_Static_assert(offsetof(work_page_stopped, step_index) == 8, "page_stopped.step_index at 8");
_Static_assert(offsetof(work_page_stopped, state) == 10, "page_stopped.state at 10");
_Static_assert(offsetof(work_page_stopped, why) == 11, "page_stopped.why at 11");
_Static_assert(offsetof(work_page_stopped, outcome) == 12, "page_stopped.outcome at 12");
_Static_assert(offsetof(work_page_stopped, question) == 13, "page_stopped.question at 13");
_Static_assert(offsetof(work_page_stopped, screen) == 14, "page_stopped.screen at 14");
_Static_assert(offsetof(work_page_stopped, part) == 15, "page_stopped.part at 15");
_Static_assert(offsetof(work_page_stopped, request_num) == 16, "page_stopped.request_num at 16");
_Static_assert(sizeof(work_site_looking_set) == WORK_SITE_LOOKING_SET_BYTES, "site_looking_set is 80 bytes");
_Static_assert(offsetof(work_site_looking_set, site_hash) == 32, "site_looking_set.site_hash at 32");
_Static_assert(offsetof(work_site_looking_set, changed_time_us) == 64, "site_looking_set.changed_time_us at 64");
_Static_assert(offsetof(work_site_looking_set, person_id) == 72, "site_looking_set.person_id at 72");
_Static_assert(offsetof(work_site_looking_set, released) == 76, "site_looking_set.released at 76");
_Static_assert(offsetof(work_site_looking_set, sender) == 77, "site_looking_set.sender at 77");
_Static_assert(sizeof(work_page_release_wanted) == WORK_PAGE_RELEASE_WANTED_BYTES, "page_release_wanted is 16 bytes");
_Static_assert(offsetof(work_page_release_wanted, run_id) == 8, "page_release_wanted.run_id at 8");
_Static_assert(offsetof(work_page_release_wanted, state) == 12, "page_release_wanted.state at 12");
_Static_assert(sizeof(work_page_released) == WORK_PAGE_RELEASED_BYTES, "page_released is 16 bytes");
_Static_assert(offsetof(work_page_released, run_id) == 8, "page_released.run_id at 8");
_Static_assert(sizeof(work_page_link_wanted) == WORK_PAGE_LINK_WANTED_BYTES, "page_link_wanted is 80 bytes");
_Static_assert(offsetof(work_page_link_wanted, site_hash) == 32, "page_link_wanted.site_hash at 32");
_Static_assert(offsetof(work_page_link_wanted, request_num) == 64, "page_link_wanted.request_num at 64");
_Static_assert(offsetof(work_page_link_wanted, run_id) == 72, "page_link_wanted.run_id at 72");
_Static_assert(sizeof(work_page_link_written) == WORK_PAGE_LINK_WRITTEN_BYTES, "page_link_written is 16 bytes");
_Static_assert(offsetof(work_page_link_written, run_id) == 8, "page_link_written.run_id at 8");
_Static_assert(offsetof(work_page_link_written, answer) == 12, "page_link_written.answer at 12");
_Static_assert(WORK_PAGE_STEPS_TAIL_MAX == WORK_PAGE_STEPS_MAX * WORK_PAGE_STEP_BYTES, "page steps tail is 64 records");
_Static_assert(WORK_PAGE_PARTS_MAX * WORK_PAGE_PART_CONTROLS == WORK_PAGE_CONTROLS_MAX, "a screen fits its parts");

#endif
