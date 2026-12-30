#ifndef LIB_MOD_RELBOOK_CATALOG_RELBOOK_CATALOG_H
#define LIB_MOD_RELBOOK_CATALOG_RELBOOK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RELEASE_NAME_MOST = 47,
    RELEASE_PLAN_MOST = 4096,
    RELEASE_DECLARATION_MOST = 8192,
    RELEASE_TEXT_MOST = 12288,
    RELEASE_STEPS_MOST = 16,
    RELEASE_WHOLE = 10000,
    RELEASE_PROPERTY_LAST = 3,
    RELEASE_DIFFERED_MOST = 20,
    RELEASE_DIGEST_BYTES = 32,
    RELEASE_MARK_BYTES = 32,
    RELEASE_COMMIT_BYTES = 32,
    RELEASE_PIECE_BYTES = 16,
    RELEASE_FIGURE_BYTES = 32
};

enum { RELEASE_GREEN = 1, RELEASE_NOT_PROVEN = 2 };

enum { RELEASE_AS_FILE = 1, RELEASE_AS_SWITCH = 2, RELEASE_AS_WHOLE = 3 };

enum {
    RELEASE_NOT_BEGUN = 0,
    RELEASE_SHADOW = 1,
    RELEASE_ON_A_COPY = 2,
    RELEASE_ONE_PERSON = 3,
    RELEASE_A_SHARE = 4,
    RELEASE_TO_ALL = 5,
    RELEASE_ATTACHED = 6
};

enum { RELEASE_BY_PLAN = 1, RELEASE_BY_PERSON = 2 };

enum { RELEASE_REACH_NOBODY = 0, RELEASE_REACH_ONE = 1, RELEASE_REACH_SHARE = 2, RELEASE_REACH_ALL = 3 };

enum {
    RELEASE_ALWAYS_WAITS = 0,
    RELEASE_PLAN_SAYS_YES = 1,
    RELEASE_REPLAY_PROVES_NOTHING = 2,
    RELEASE_PERSON_UNKNOWN = 3,
    RELEASE_GOT_WORSE = 4,
    RELEASE_TOO_FEW = 5,
    RELEASE_BASE_CHANGED = 6
};

enum { RELEASE_NO_YES = 0, RELEASE_QUESTION = 1, RELEASE_ACT = 2, RELEASE_PRESS = 3 };

enum { RELEASE_FROM_PERSON = 1, RELEASE_FROM_FACTORY = 2 };

enum { RELEASE_STOP = 1, RELEASE_SEND_BACK = 2 };

enum {
    RELEASE_BY_DIFFERENCE = 1,
    RELEASE_BY_MISSING = 2,
    RELEASE_BY_DEATH = 3,
    RELEASE_BY_LATE = 4,
    RELEASE_BY_SLOW = 5,
    RELEASE_BY_WORSE = 6,
    RELEASE_BY_SILENCE = 7,
    RELEASE_BY_REQUEST = 8
};

enum {
    RELEASE_LIVE = 1,
    RELEASE_TAKEN_BACK = 2,
    RELEASE_SENT_BACK = 3,
    RELEASE_WAY_BACK_FAILED = 4,
    RELEASE_REFUSED = 5,
    RELEASE_NOTHING = 6,
    RELEASE_KNOWN = 7,
    RELEASE_NOT_STOPPED = 8
};

enum { RELEASE_REASON_OWN = 0, RELEASE_REASON_PLAN = 1, RELEASE_REASON_DECLARATION = 2 };

enum {
    RELEASE_NO_REASON = 0,
    RELEASE_THE_GUARD = 1,
    RELEASE_A_WORD = 2,
    RELEASE_PLAN_IS_OVER = 3,
    RELEASE_OLD_NUMBER = 4,
    RELEASE_WAS_STOPPED = 5,
    RELEASE_BOOK_FULL = 6,
    RELEASE_SYSTEMS_FULL = 7,
    RELEASE_UNKNOWN_PROPERTY = 8,
    RELEASE_FROM_ANOTHER_VERSION = 9,
    RELEASE_WAY_NOT_SERVED = 10,
    RELEASE_YES_OF_NO_KIND = 11,
    RELEASE_NUMBER_JUMPS = 12,
    RELEASE_PROJECTS_FULL = 13,
    RELEASE_BELOW_WAS_STOPPED = 14,
    RELEASE_NO_SUCH_VERSION = 15,
    RELEASE_WITHOUT_PERSON = 16,
    RELEASE_WAS_LIVE = 17
};

enum { RELEASE_FROZEN_BY_PERSON = 1, RELEASE_FROZEN_BY_FACTORY = 2, RELEASE_FROZEN_BY_TEST = 3 };

enum { RELEASE_NOT_JUDGED = 0, RELEASE_JUDGED_TOO_FEW = 1, RELEASE_JUDGED_NOT_WORSE = 2, RELEASE_JUDGED_WORSE = 3 };

enum {
    RELEASE_FOUND_FROM_RELEASE = 1,
    RELEASE_FOUND_GONE_BACK = 2,
    RELEASE_FOUND_BY_HAND = 3,
    RELEASE_FOUND_NOT_KNOWN = 4
};

typedef struct release_ordered {
    uint64_t release;
    uint64_t approval;
    uint8_t piece[RELEASE_PIECE_BYTES];
    uint8_t old_digest[RELEASE_DIGEST_BYTES];
    uint8_t new_digest[RELEASE_DIGEST_BYTES];
    uint8_t mark[RELEASE_MARK_BYTES];
    uint32_t person;
    uint16_t name_bytes;
    uint16_t plan_bytes;
    uint16_t declaration_bytes;
    uint8_t replay;
    uint8_t way;
    uint32_t project;
    uint8_t commit[RELEASE_COMMIT_BYTES];
    uint32_t approved_by;
    uint8_t approval_what;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint64_t spare_number;
} release_ordered;

typedef struct release_person_found {
    uint64_t release;
    uint64_t customer;
    uint32_t project;
    uint32_t spare_number;
} release_person_found;

typedef struct release_copy_ready {
    uint64_t release;
    int64_t until_us;
    uint32_t project;
    uint32_t spare_number;
} release_copy_ready;

typedef struct release_moved {
    uint64_t release;
    uint32_t share;
    uint32_t value;
    uint16_t step;
    uint8_t stage;
    uint8_t by_whom;
    uint8_t property;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint32_t project;
    uint32_t spare_number;
} release_moved;

typedef struct release_yes_wanted {
    uint64_t release;
    uint16_t step;
    uint8_t reach;
    uint8_t now_at;
    uint8_t why;
    uint8_t spare_byte;
    uint16_t spare_code;
    uint32_t project;
    uint32_t round;
    uint64_t spare_number;
} release_yes_wanted;

typedef struct release_agreed {
    uint64_t release;
    uint64_t number;
    uint32_t person;
    uint16_t step;
    uint8_t what;
    uint8_t spare_byte;
    uint32_t project;
    uint32_t round;
    uint64_t spare_number;
} release_agreed;

typedef struct release_stop_asked {
    uint64_t release;
    uint64_t question;
    uint32_t person;
    uint8_t from_whom;
    uint8_t why;
    uint8_t question_what;
    uint8_t spare_byte;
    uint32_t project;
    uint32_t spare_number;
} release_stop_asked;

typedef struct release_differed {
    uint64_t release;
    uint64_t sequence;
    uint64_t before;
    uint64_t after;
    uint16_t kind;
    uint16_t spare_code;
    uint32_t field;
    uint32_t project;
    uint32_t spare_number;
} release_differed;

typedef struct release_stopped {
    uint64_t release;
    uint64_t value;
    uint64_t limit;
    uint64_t sequence;
    uint64_t wrong_given;
    uint16_t kind;
    uint8_t reason;
    uint8_t stage;
    uint16_t spare_figure;
    uint16_t spare_system;
    uint32_t project;
    uint32_t spare_number;
} release_stopped;

typedef struct release_ended {
    uint64_t release;
    uint64_t compared;
    uint64_t wanted;
    uint64_t wrong;
    uint32_t line;
    uint8_t result;
    uint8_t reason;
    uint8_t reasons_of;
    uint8_t spare_byte;
    uint32_t project;
    uint32_t spare_number;
} release_ended;

typedef struct release_frozen {
    uint32_t person;
    uint8_t is_on;
    uint8_t reason;
    uint16_t spare_code;
    uint32_t project;
    uint32_t spare_number;
} release_frozen;

typedef struct release_figures_wanted {
    uint64_t release;
    uint32_t answers;
    uint16_t step;
    uint8_t judge;
    uint8_t named;
    uint32_t project;
    uint32_t round;
    uint64_t spare_number;
} release_figures_wanted;

typedef struct release_figures {
    uint64_t release;
    uint64_t compared;
    uint64_t wanted;
    uint64_t wrong;
    uint64_t due;
    uint64_t shown;
    uint16_t step;
    uint8_t ready;
    uint8_t judged;
    uint8_t named;
    uint8_t spare_byte;
    uint16_t spare_code;
    char figure[RELEASE_FIGURE_BYTES];
    uint32_t before_cases;
    uint32_t before_total;
    uint32_t now_cases;
    uint32_t now_total;
    uint32_t counted;
    uint32_t needed;
    uint32_t project;
    uint32_t round;
    uint64_t spare_number;
} release_figures;

typedef struct release_found_live {
    uint32_t project;
    uint16_t name_bytes;
    uint8_t by_whom;
    uint8_t spare_byte;
    uint64_t journal_line;
    uint8_t digest[RELEASE_DIGEST_BYTES];
    uint8_t before[RELEASE_DIGEST_BYTES];
    uint8_t commit[RELEASE_COMMIT_BYTES];
    uint64_t spare_number;
} release_found_live;

_Static_assert(sizeof(release_ordered) == 192, "release_ordered is 192 bytes");
_Static_assert(offsetof(release_ordered, release) == 0, "release_ordered.release is at 0");
_Static_assert(offsetof(release_ordered, approval) == 8, "release_ordered.approval is at 8");
_Static_assert(offsetof(release_ordered, piece) == 16, "release_ordered.piece is at 16");
_Static_assert(offsetof(release_ordered, old_digest) == 32, "release_ordered.old_digest is at 32");
_Static_assert(offsetof(release_ordered, new_digest) == 64, "release_ordered.new_digest is at 64");
_Static_assert(offsetof(release_ordered, mark) == 96, "release_ordered.mark is at 96");
_Static_assert(offsetof(release_ordered, person) == 128, "release_ordered.person is at 128");
_Static_assert(offsetof(release_ordered, name_bytes) == 132, "release_ordered.name_bytes is at 132");
_Static_assert(offsetof(release_ordered, plan_bytes) == 134, "release_ordered.plan_bytes is at 134");
_Static_assert(offsetof(release_ordered, declaration_bytes) == 136, "release_ordered.declaration_bytes is at 136");
_Static_assert(offsetof(release_ordered, replay) == 138, "release_ordered.replay is at 138");
_Static_assert(offsetof(release_ordered, way) == 139, "release_ordered.way is at 139");
_Static_assert(offsetof(release_ordered, project) == 140, "release_ordered.project is at 140");
_Static_assert(offsetof(release_ordered, commit) == 144, "release_ordered.commit is at 144");
_Static_assert(offsetof(release_ordered, approved_by) == 176, "release_ordered.approved_by is at 176");
_Static_assert(offsetof(release_ordered, approval_what) == 180, "release_ordered.approval_what is at 180");
_Static_assert(offsetof(release_ordered, spare_byte) == 181, "release_ordered.spare_byte is at 181");
_Static_assert(offsetof(release_ordered, spare_code) == 182, "release_ordered.spare_code is at 182");
_Static_assert(offsetof(release_ordered, spare_number) == 184, "release_ordered.spare_number is at 184");

_Static_assert(sizeof(release_person_found) == 24, "release_person_found is 24 bytes");
_Static_assert(offsetof(release_person_found, release) == 0, "release_person_found.release is at 0");
_Static_assert(offsetof(release_person_found, customer) == 8, "release_person_found.customer is at 8");
_Static_assert(offsetof(release_person_found, project) == 16, "release_person_found.project is at 16");
_Static_assert(offsetof(release_person_found, spare_number) == 20, "release_person_found.spare_number is at 20");

_Static_assert(sizeof(release_copy_ready) == 24, "release_copy_ready is 24 bytes");
_Static_assert(offsetof(release_copy_ready, release) == 0, "release_copy_ready.release is at 0");
_Static_assert(offsetof(release_copy_ready, until_us) == 8, "release_copy_ready.until_us is at 8");
_Static_assert(offsetof(release_copy_ready, project) == 16, "release_copy_ready.project is at 16");
_Static_assert(offsetof(release_copy_ready, spare_number) == 20, "release_copy_ready.spare_number is at 20");

_Static_assert(sizeof(release_moved) == 32, "release_moved is 32 bytes");
_Static_assert(offsetof(release_moved, release) == 0, "release_moved.release is at 0");
_Static_assert(offsetof(release_moved, share) == 8, "release_moved.share is at 8");
_Static_assert(offsetof(release_moved, value) == 12, "release_moved.value is at 12");
_Static_assert(offsetof(release_moved, step) == 16, "release_moved.step is at 16");
_Static_assert(offsetof(release_moved, stage) == 18, "release_moved.stage is at 18");
_Static_assert(offsetof(release_moved, by_whom) == 19, "release_moved.by_whom is at 19");
_Static_assert(offsetof(release_moved, property) == 20, "release_moved.property is at 20");
_Static_assert(offsetof(release_moved, spare_byte) == 21, "release_moved.spare_byte is at 21");
_Static_assert(offsetof(release_moved, spare_code) == 22, "release_moved.spare_code is at 22");
_Static_assert(offsetof(release_moved, project) == 24, "release_moved.project is at 24");
_Static_assert(offsetof(release_moved, spare_number) == 28, "release_moved.spare_number is at 28");

_Static_assert(sizeof(release_yes_wanted) == 32, "release_yes_wanted is 32 bytes");
_Static_assert(offsetof(release_yes_wanted, release) == 0, "release_yes_wanted.release is at 0");
_Static_assert(offsetof(release_yes_wanted, step) == 8, "release_yes_wanted.step is at 8");
_Static_assert(offsetof(release_yes_wanted, reach) == 10, "release_yes_wanted.reach is at 10");
_Static_assert(offsetof(release_yes_wanted, now_at) == 11, "release_yes_wanted.now_at is at 11");
_Static_assert(offsetof(release_yes_wanted, why) == 12, "release_yes_wanted.why is at 12");
_Static_assert(offsetof(release_yes_wanted, spare_byte) == 13, "release_yes_wanted.spare_byte is at 13");
_Static_assert(offsetof(release_yes_wanted, spare_code) == 14, "release_yes_wanted.spare_code is at 14");
_Static_assert(offsetof(release_yes_wanted, project) == 16, "release_yes_wanted.project is at 16");
_Static_assert(offsetof(release_yes_wanted, round) == 20, "release_yes_wanted.round is at 20");
_Static_assert(offsetof(release_yes_wanted, spare_number) == 24, "release_yes_wanted.spare_number is at 24");

_Static_assert(sizeof(release_agreed) == 40, "release_agreed is 40 bytes");
_Static_assert(offsetof(release_agreed, release) == 0, "release_agreed.release is at 0");
_Static_assert(offsetof(release_agreed, number) == 8, "release_agreed.number is at 8");
_Static_assert(offsetof(release_agreed, person) == 16, "release_agreed.person is at 16");
_Static_assert(offsetof(release_agreed, step) == 20, "release_agreed.step is at 20");
_Static_assert(offsetof(release_agreed, what) == 22, "release_agreed.what is at 22");
_Static_assert(offsetof(release_agreed, spare_byte) == 23, "release_agreed.spare_byte is at 23");
_Static_assert(offsetof(release_agreed, project) == 24, "release_agreed.project is at 24");
_Static_assert(offsetof(release_agreed, round) == 28, "release_agreed.round is at 28");
_Static_assert(offsetof(release_agreed, spare_number) == 32, "release_agreed.spare_number is at 32");

_Static_assert(sizeof(release_stop_asked) == 32, "release_stop_asked is 32 bytes");
_Static_assert(offsetof(release_stop_asked, release) == 0, "release_stop_asked.release is at 0");
_Static_assert(offsetof(release_stop_asked, question) == 8, "release_stop_asked.question is at 8");
_Static_assert(offsetof(release_stop_asked, person) == 16, "release_stop_asked.person is at 16");
_Static_assert(offsetof(release_stop_asked, from_whom) == 20, "release_stop_asked.from_whom is at 20");
_Static_assert(offsetof(release_stop_asked, why) == 21, "release_stop_asked.why is at 21");
_Static_assert(offsetof(release_stop_asked, question_what) == 22, "release_stop_asked.question_what is at 22");
_Static_assert(offsetof(release_stop_asked, spare_byte) == 23, "release_stop_asked.spare_byte is at 23");
_Static_assert(offsetof(release_stop_asked, project) == 24, "release_stop_asked.project is at 24");
_Static_assert(offsetof(release_stop_asked, spare_number) == 28, "release_stop_asked.spare_number is at 28");

_Static_assert(sizeof(release_differed) == 48, "release_differed is 48 bytes");
_Static_assert(offsetof(release_differed, release) == 0, "release_differed.release is at 0");
_Static_assert(offsetof(release_differed, sequence) == 8, "release_differed.sequence is at 8");
_Static_assert(offsetof(release_differed, before) == 16, "release_differed.before is at 16");
_Static_assert(offsetof(release_differed, after) == 24, "release_differed.after is at 24");
_Static_assert(offsetof(release_differed, kind) == 32, "release_differed.kind is at 32");
_Static_assert(offsetof(release_differed, spare_code) == 34, "release_differed.spare_code is at 34");
_Static_assert(offsetof(release_differed, field) == 36, "release_differed.field is at 36");
_Static_assert(offsetof(release_differed, project) == 40, "release_differed.project is at 40");
_Static_assert(offsetof(release_differed, spare_number) == 44, "release_differed.spare_number is at 44");

_Static_assert(sizeof(release_stopped) == 56, "release_stopped is 56 bytes");
_Static_assert(offsetof(release_stopped, release) == 0, "release_stopped.release is at 0");
_Static_assert(offsetof(release_stopped, value) == 8, "release_stopped.value is at 8");
_Static_assert(offsetof(release_stopped, limit) == 16, "release_stopped.limit is at 16");
_Static_assert(offsetof(release_stopped, sequence) == 24, "release_stopped.sequence is at 24");
_Static_assert(offsetof(release_stopped, wrong_given) == 32, "release_stopped.wrong_given is at 32");
_Static_assert(offsetof(release_stopped, kind) == 40, "release_stopped.kind is at 40");
_Static_assert(offsetof(release_stopped, reason) == 42, "release_stopped.reason is at 42");
_Static_assert(offsetof(release_stopped, stage) == 43, "release_stopped.stage is at 43");
_Static_assert(offsetof(release_stopped, spare_figure) == 44, "release_stopped.spare_figure is at 44");
_Static_assert(offsetof(release_stopped, spare_system) == 46, "release_stopped.spare_system is at 46");
_Static_assert(offsetof(release_stopped, project) == 48, "release_stopped.project is at 48");
_Static_assert(offsetof(release_stopped, spare_number) == 52, "release_stopped.spare_number is at 52");

_Static_assert(sizeof(release_ended) == 48, "release_ended is 48 bytes");
_Static_assert(offsetof(release_ended, release) == 0, "release_ended.release is at 0");
_Static_assert(offsetof(release_ended, compared) == 8, "release_ended.compared is at 8");
_Static_assert(offsetof(release_ended, wanted) == 16, "release_ended.wanted is at 16");
_Static_assert(offsetof(release_ended, wrong) == 24, "release_ended.wrong is at 24");
_Static_assert(offsetof(release_ended, line) == 32, "release_ended.line is at 32");
_Static_assert(offsetof(release_ended, result) == 36, "release_ended.result is at 36");
_Static_assert(offsetof(release_ended, reason) == 37, "release_ended.reason is at 37");
_Static_assert(offsetof(release_ended, reasons_of) == 38, "release_ended.reasons_of is at 38");
_Static_assert(offsetof(release_ended, spare_byte) == 39, "release_ended.spare_byte is at 39");
_Static_assert(offsetof(release_ended, project) == 40, "release_ended.project is at 40");
_Static_assert(offsetof(release_ended, spare_number) == 44, "release_ended.spare_number is at 44");

_Static_assert(sizeof(release_frozen) == 16, "release_frozen is 16 bytes");
_Static_assert(offsetof(release_frozen, person) == 0, "release_frozen.person is at 0");
_Static_assert(offsetof(release_frozen, is_on) == 4, "release_frozen.is_on is at 4");
_Static_assert(offsetof(release_frozen, reason) == 5, "release_frozen.reason is at 5");
_Static_assert(offsetof(release_frozen, spare_code) == 6, "release_frozen.spare_code is at 6");
_Static_assert(offsetof(release_frozen, project) == 8, "release_frozen.project is at 8");
_Static_assert(offsetof(release_frozen, spare_number) == 12, "release_frozen.spare_number is at 12");

_Static_assert(sizeof(release_figures_wanted) == 32, "release_figures_wanted is 32 bytes");
_Static_assert(offsetof(release_figures_wanted, release) == 0, "release_figures_wanted.release is at 0");
_Static_assert(offsetof(release_figures_wanted, answers) == 8, "release_figures_wanted.answers is at 8");
_Static_assert(offsetof(release_figures_wanted, step) == 12, "release_figures_wanted.step is at 12");
_Static_assert(offsetof(release_figures_wanted, judge) == 14, "release_figures_wanted.judge is at 14");
_Static_assert(offsetof(release_figures_wanted, named) == 15, "release_figures_wanted.named is at 15");
_Static_assert(offsetof(release_figures_wanted, project) == 16, "release_figures_wanted.project is at 16");
_Static_assert(offsetof(release_figures_wanted, round) == 20, "release_figures_wanted.round is at 20");
_Static_assert(offsetof(release_figures_wanted, spare_number) == 24, "release_figures_wanted.spare_number is at 24");

_Static_assert(sizeof(release_figures) == 128, "release_figures is 128 bytes");
_Static_assert(offsetof(release_figures, release) == 0, "release_figures.release is at 0");
_Static_assert(offsetof(release_figures, compared) == 8, "release_figures.compared is at 8");
_Static_assert(offsetof(release_figures, wanted) == 16, "release_figures.wanted is at 16");
_Static_assert(offsetof(release_figures, wrong) == 24, "release_figures.wrong is at 24");
_Static_assert(offsetof(release_figures, due) == 32, "release_figures.due is at 32");
_Static_assert(offsetof(release_figures, shown) == 40, "release_figures.shown is at 40");
_Static_assert(offsetof(release_figures, step) == 48, "release_figures.step is at 48");
_Static_assert(offsetof(release_figures, ready) == 50, "release_figures.ready is at 50");
_Static_assert(offsetof(release_figures, judged) == 51, "release_figures.judged is at 51");
_Static_assert(offsetof(release_figures, named) == 52, "release_figures.named is at 52");
_Static_assert(offsetof(release_figures, spare_byte) == 53, "release_figures.spare_byte is at 53");
_Static_assert(offsetof(release_figures, spare_code) == 54, "release_figures.spare_code is at 54");
_Static_assert(offsetof(release_figures, figure) == 56, "release_figures.figure is at 56");
_Static_assert(offsetof(release_figures, before_cases) == 88, "release_figures.before_cases is at 88");
_Static_assert(offsetof(release_figures, before_total) == 92, "release_figures.before_total is at 92");
_Static_assert(offsetof(release_figures, now_cases) == 96, "release_figures.now_cases is at 96");
_Static_assert(offsetof(release_figures, now_total) == 100, "release_figures.now_total is at 100");
_Static_assert(offsetof(release_figures, counted) == 104, "release_figures.counted is at 104");
_Static_assert(offsetof(release_figures, needed) == 108, "release_figures.needed is at 108");
_Static_assert(offsetof(release_figures, project) == 112, "release_figures.project is at 112");
_Static_assert(offsetof(release_figures, round) == 116, "release_figures.round is at 116");
_Static_assert(offsetof(release_figures, spare_number) == 120, "release_figures.spare_number is at 120");

_Static_assert(sizeof(release_found_live) == 120, "release_found_live is 120 bytes");
_Static_assert(offsetof(release_found_live, project) == 0, "release_found_live.project is at 0");
_Static_assert(offsetof(release_found_live, name_bytes) == 4, "release_found_live.name_bytes is at 4");
_Static_assert(offsetof(release_found_live, by_whom) == 6, "release_found_live.by_whom is at 6");
_Static_assert(offsetof(release_found_live, spare_byte) == 7, "release_found_live.spare_byte is at 7");
_Static_assert(offsetof(release_found_live, journal_line) == 8, "release_found_live.journal_line is at 8");
_Static_assert(offsetof(release_found_live, digest) == 16, "release_found_live.digest is at 16");
_Static_assert(offsetof(release_found_live, before) == 48, "release_found_live.before is at 48");
_Static_assert(offsetof(release_found_live, commit) == 80, "release_found_live.commit is at 80");
_Static_assert(offsetof(release_found_live, spare_number) == 112, "release_found_live.spare_number is at 112");

extern const ev_entry release_ordered_entry;
extern const ev_entry release_person_found_entry;
extern const ev_entry release_copy_ready_entry;
extern const ev_entry release_moved_entry;
extern const ev_entry release_yes_wanted_entry;
extern const ev_entry release_agreed_entry;
extern const ev_entry release_stop_asked_entry;
extern const ev_entry release_differed_entry;
extern const ev_entry release_stopped_entry;
extern const ev_entry release_ended_entry;
extern const ev_entry release_frozen_entry;
extern const ev_entry release_figures_wanted_entry;
extern const ev_entry release_figures_entry;
extern const ev_entry release_found_live_entry;
extern const ev_catalog release_library;

#endif
