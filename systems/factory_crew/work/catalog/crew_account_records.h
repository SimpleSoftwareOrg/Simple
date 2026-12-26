#ifndef SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_ACCOUNT_RECORDS_H
#define SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_ACCOUNT_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CREW_DIGEST_BYTES = 32,
    CREW_TEXT_MOST = 512,
    CREW_NAME_MOST = 64,
    CREW_SEAL_ROOM = 40,
    CREW_NAME_HELD_MOST = CREW_NAME_MOST + CREW_SEAL_ROOM,
    CREW_MODEL_MOST = 64
};

enum { CREW_WHOLE_MILLI = 1000, CREW_RUNS_MOST = 64, CREW_VENDOR_MOST = 32, CREW_PROGRAM_MOST = 32 };

enum { CREW_PLAIN_TEXT = 0, CREW_SEAL_MOST = 255 };

enum { CREW_ANTHROPIC = 1, CREW_GOOGLE = 2, CREW_OPENCODE = 3 };

enum { CREW_CALLER_PERSON = 1, CREW_CALLER_PROGRAM = 2 };

enum {
    CREW_ASK_ACCOUNT = 1,
    CREW_ASK_GOAL = 2,
    CREW_ASK_RESERVE = 3,
    CREW_ASK_RUNS = 4,
    CREW_ASK_WORD = 5,
    CREW_ASK_CLOSE = 6,
    CREW_ASK_LEND = 7,
    CREW_ASK_TAKE_BACK = 8,
    CREW_ASK_BIND = 9,
    CREW_ASK_BIND_NEXT = 10,
    CREW_ASK_VENDOR_RULE = 11,
    CREW_ASK_RESET_HELD = 12,
    CREW_ASK_PURSE_MONTH = 13,
    CREW_ASK_PURSE_ONCE = 14,
    CREW_ASK_PURSE_COMMON = 15,
    CREW_ASK_PURSE_LIMIT = 16,
    CREW_ASK_ROLE = 17,
    CREW_ASK_PRICE = 18,
    CREW_ASK_EXAM = 19,
    CREW_ASK_BILL = 20
};

enum {
    CREW_DONE = 1,
    CREW_NOT_YOURS = 2,
    CREW_NOT_FOUND = 3,
    CREW_FULL = 4,
    CREW_BAD_VALUE = 5,
    CREW_VENDOR_FORBIDS = 6,
    CREW_VENDOR_NOT_KNOWN = 7,
    CREW_NOT_AGREED = 8,
    CREW_WITHDRAWN = 9
};

enum { CREW_BY_PLAN = 1, CREW_BY_KEY = 2 };

enum {
    CREW_CHANGED_GOAL = 1,
    CREW_CHANGED_RESERVE = 2,
    CREW_CHANGED_RUNS = 3,
    CREW_CHANGED_WORD = 4,
    CREW_CHANGED_CLOSED = 5
};

enum { CREW_NO_WORD = 0, CREW_WORD_RUN = 1, CREW_WORD_SLOW = 2, CREW_WORD_STOP = 3, CREW_WORD_MORE = 4 };

enum { CREW_LENT = 1, CREW_TAKEN_BACK = 2, CREW_LOAN_OVER = 3 };

enum { CREW_NOT_KNOWN = 0, CREW_YES = 1, CREW_NO = 2 };

enum { CREW_CHANGE_NEVER = 1, CREW_CHANGE_BY_PERSON = 2, CREW_CHANGE_BY_ITSELF = 3 };

typedef struct crew_asked {
    uint64_t answer_to;
    uint64_t person;
    uint64_t about;
    uint64_t second;
    uint64_t value;
    int64_t until_us;
    uint16_t text_bytes;
    uint8_t what;
    uint8_t caller;
    uint8_t text_seal;
    uint8_t reserved[3];
} crew_asked;

typedef struct crew_answered {
    uint64_t asked;
    uint64_t made;
    uint8_t result;
    uint8_t reserved[7];
} crew_answered;

typedef struct crew_account_added {
    uint64_t account;
    uint64_t person;
    uint64_t login;
    uint32_t login_version;
    uint16_t goal_milli;
    uint16_t reserve_milli;
    uint16_t runs_at_once;
    uint16_t name_bytes;
    uint8_t vendor;
    uint8_t basis;
    uint8_t own_work;
    uint8_t name_seal;
} crew_account_added;

typedef struct crew_account_changed {
    uint64_t account;
    uint64_t person;
    int64_t until_us;
    uint32_t value;
    uint8_t what;
    uint8_t reserved[3];
} crew_account_changed;

typedef struct crew_account_lent {
    uint64_t account;
    uint64_t owner;
    uint64_t person;
    uint64_t goal;
    int64_t until_us;
    uint8_t state;
    uint8_t reserved[7];
} crew_account_lent;

typedef struct crew_account_bound {
    uint64_t goal;
    uint64_t account;
    uint64_t person;
    uint8_t vendor;
    uint8_t reserved[7];
} crew_account_bound;

typedef struct crew_vendor_rule {
    int64_t read_us;
    uint64_t person;
    uint8_t page_digest[CREW_DIGEST_BYTES];
    uint8_t vendor;
    uint8_t own_program_only;
    uint8_t login_on_server;
    uint8_t account_change;
    uint8_t public_code;
    uint8_t reserved[3];
} crew_vendor_rule;

_Static_assert(sizeof(crew_asked) == 56, "crew_asked is 56 bytes");
_Static_assert(offsetof(crew_asked, answer_to) == 0, "crew_asked.answer_to is at 0");
_Static_assert(offsetof(crew_asked, person) == 8, "crew_asked.person is at 8");
_Static_assert(offsetof(crew_asked, about) == 16, "crew_asked.about is at 16");
_Static_assert(offsetof(crew_asked, second) == 24, "crew_asked.second is at 24");
_Static_assert(offsetof(crew_asked, value) == 32, "crew_asked.value is at 32");
_Static_assert(offsetof(crew_asked, until_us) == 40, "crew_asked.until_us is at 40");
_Static_assert(offsetof(crew_asked, text_bytes) == 48, "crew_asked.text_bytes is at 48");
_Static_assert(offsetof(crew_asked, what) == 50, "crew_asked.what is at 50");
_Static_assert(offsetof(crew_asked, caller) == 51, "crew_asked.caller is at 51");
_Static_assert(offsetof(crew_asked, text_seal) == 52, "crew_asked.text_seal is at 52");
_Static_assert(offsetof(crew_asked, reserved) == 53, "crew_asked.reserved is at 53");

_Static_assert(sizeof(crew_answered) == 24, "crew_answered is 24 bytes");
_Static_assert(offsetof(crew_answered, asked) == 0, "crew_answered.asked is at 0");
_Static_assert(offsetof(crew_answered, made) == 8, "crew_answered.made is at 8");
_Static_assert(offsetof(crew_answered, result) == 16, "crew_answered.result is at 16");
_Static_assert(offsetof(crew_answered, reserved) == 17, "crew_answered.reserved is at 17");

_Static_assert(sizeof(crew_account_added) == 40, "crew_account_added is 40 bytes");
_Static_assert(offsetof(crew_account_added, account) == 0, "crew_account_added.account is at 0");
_Static_assert(offsetof(crew_account_added, person) == 8, "crew_account_added.person is at 8");
_Static_assert(offsetof(crew_account_added, login) == 16, "crew_account_added.login is at 16");
_Static_assert(offsetof(crew_account_added, login_version) == 24, "crew_account_added.login_version is at 24");
_Static_assert(offsetof(crew_account_added, goal_milli) == 28, "crew_account_added.goal_milli is at 28");
_Static_assert(offsetof(crew_account_added, reserve_milli) == 30, "crew_account_added.reserve_milli is at 30");
_Static_assert(offsetof(crew_account_added, runs_at_once) == 32, "crew_account_added.runs_at_once is at 32");
_Static_assert(offsetof(crew_account_added, name_bytes) == 34, "crew_account_added.name_bytes is at 34");
_Static_assert(offsetof(crew_account_added, vendor) == 36, "crew_account_added.vendor is at 36");
_Static_assert(offsetof(crew_account_added, basis) == 37, "crew_account_added.basis is at 37");
_Static_assert(offsetof(crew_account_added, own_work) == 38, "crew_account_added.own_work is at 38");
_Static_assert(offsetof(crew_account_added, name_seal) == 39, "crew_account_added.name_seal is at 39");

_Static_assert(sizeof(crew_account_changed) == 32, "crew_account_changed is 32 bytes");
_Static_assert(offsetof(crew_account_changed, account) == 0, "crew_account_changed.account is at 0");
_Static_assert(offsetof(crew_account_changed, person) == 8, "crew_account_changed.person is at 8");
_Static_assert(offsetof(crew_account_changed, until_us) == 16, "crew_account_changed.until_us is at 16");
_Static_assert(offsetof(crew_account_changed, value) == 24, "crew_account_changed.value is at 24");
_Static_assert(offsetof(crew_account_changed, what) == 28, "crew_account_changed.what is at 28");
_Static_assert(offsetof(crew_account_changed, reserved) == 29, "crew_account_changed.reserved is at 29");

_Static_assert(sizeof(crew_account_lent) == 48, "crew_account_lent is 48 bytes");
_Static_assert(offsetof(crew_account_lent, account) == 0, "crew_account_lent.account is at 0");
_Static_assert(offsetof(crew_account_lent, owner) == 8, "crew_account_lent.owner is at 8");
_Static_assert(offsetof(crew_account_lent, person) == 16, "crew_account_lent.person is at 16");
_Static_assert(offsetof(crew_account_lent, goal) == 24, "crew_account_lent.goal is at 24");
_Static_assert(offsetof(crew_account_lent, until_us) == 32, "crew_account_lent.until_us is at 32");
_Static_assert(offsetof(crew_account_lent, state) == 40, "crew_account_lent.state is at 40");
_Static_assert(offsetof(crew_account_lent, reserved) == 41, "crew_account_lent.reserved is at 41");

_Static_assert(sizeof(crew_account_bound) == 32, "crew_account_bound is 32 bytes");
_Static_assert(offsetof(crew_account_bound, goal) == 0, "crew_account_bound.goal is at 0");
_Static_assert(offsetof(crew_account_bound, account) == 8, "crew_account_bound.account is at 8");
_Static_assert(offsetof(crew_account_bound, person) == 16, "crew_account_bound.person is at 16");
_Static_assert(offsetof(crew_account_bound, vendor) == 24, "crew_account_bound.vendor is at 24");
_Static_assert(offsetof(crew_account_bound, reserved) == 25, "crew_account_bound.reserved is at 25");

_Static_assert(sizeof(crew_vendor_rule) == 56, "crew_vendor_rule is 56 bytes");
_Static_assert(offsetof(crew_vendor_rule, read_us) == 0, "crew_vendor_rule.read_us is at 0");
_Static_assert(offsetof(crew_vendor_rule, person) == 8, "crew_vendor_rule.person is at 8");
_Static_assert(offsetof(crew_vendor_rule, page_digest) == 16, "crew_vendor_rule.page_digest is at 16");
_Static_assert(offsetof(crew_vendor_rule, vendor) == 48, "crew_vendor_rule.vendor is at 48");
_Static_assert(offsetof(crew_vendor_rule, own_program_only) == 49, "crew_vendor_rule.own_program_only is at 49");
_Static_assert(offsetof(crew_vendor_rule, login_on_server) == 50, "crew_vendor_rule.login_on_server is at 50");
_Static_assert(offsetof(crew_vendor_rule, account_change) == 51, "crew_vendor_rule.account_change is at 51");
_Static_assert(offsetof(crew_vendor_rule, public_code) == 52, "crew_vendor_rule.public_code is at 52");
_Static_assert(offsetof(crew_vendor_rule, reserved) == 53, "crew_vendor_rule.reserved is at 53");

extern const ev_entry crew_asked_entry;
extern const ev_entry crew_answered_entry;
extern const ev_entry crew_account_added_entry;
extern const ev_entry crew_account_changed_entry;
extern const ev_entry crew_account_lent_entry;
extern const ev_entry crew_account_bound_entry;
extern const ev_entry crew_vendor_rule_entry;

#endif
