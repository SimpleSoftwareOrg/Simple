#ifndef SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_COST_RECORDS_H
#define SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_COST_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_account_records.h"

enum { CREW_RECORDS_MOST = 6 };

enum {
    CREW_COST_KNOWN_TOKENS = 1,
    CREW_COST_KNOWN_PRICE = 2,
    CREW_COST_KNOWN_MONEY = 4,
    CREW_COST_KNOWN_SHARE = 8,
    CREW_COST_KNOWN_ALL = 15
};

enum {
    CREW_JUDGE_CHECKS = 1,
    CREW_JUDGE_READER = 2,
    CREW_JUDGE_LANDING = 3,
    CREW_JUDGE_RELEASE = 4,
    CREW_JUDGE_PERSON = 5
};

enum { CREW_PASSED = 1, CREW_SENT_BACK = 2, CREW_LANDED = 3, CREW_UNDONE = 4, CREW_MISSED = 5 };

enum { CREW_GROUP_GETS = 1, CREW_GROUP_CONTROL = 2 };

typedef struct crew_seat_cost {
    uint64_t run;
    uint64_t item;
    uint64_t goal;
    uint64_t account;
    uint64_t fresh_tokens;
    uint64_t cache_read_tokens;
    uint64_t cache_write_short_tokens;
    uint64_t cache_write_long_tokens;
    uint64_t out_tokens;
    uint64_t list_price;
    uint64_t money_paid;
    uint32_t share_ppm;
    uint8_t known;
    uint8_t reserved[3];
} crew_seat_cost;

typedef struct crew_goal_priced {
    uint64_t goal;
    uint64_t person;
    uint32_t price_ppm;
    uint8_t reserved[4];
} crew_goal_priced;

typedef struct crew_goal_over {
    uint64_t goal;
    uint32_t used_ppm;
    uint32_t price_ppm;
} crew_goal_over;

typedef struct crew_work_judged {
    uint64_t run;
    uint64_t item;
    uint64_t judging_run;
    uint16_t findings;
    uint16_t right;
    uint8_t judge;
    uint8_t result;
    uint8_t reserved[2];
} crew_work_judged;

typedef struct crew_exam_done {
    uint8_t exam_digest[CREW_DIGEST_BYTES];
    uint64_t tokens;
    uint64_t list_price;
    uint32_t seconds;
    uint16_t right;
    uint16_t asked;
    uint8_t job;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
    uint16_t model_bytes;
    uint8_t reserved[2];
} crew_exam_done;

typedef struct crew_brief_given {
    uint64_t run;
    uint64_t records[CREW_RECORDS_MOST];
    uint16_t bytes;
    uint8_t group;
    uint8_t count;
    uint8_t reserved[4];
} crew_brief_given;

_Static_assert(sizeof(crew_seat_cost) == 96, "crew_seat_cost is 96 bytes");
_Static_assert(offsetof(crew_seat_cost, run) == 0, "crew_seat_cost.run is at 0");
_Static_assert(offsetof(crew_seat_cost, item) == 8, "crew_seat_cost.item is at 8");
_Static_assert(offsetof(crew_seat_cost, goal) == 16, "crew_seat_cost.goal is at 16");
_Static_assert(offsetof(crew_seat_cost, account) == 24, "crew_seat_cost.account is at 24");
_Static_assert(offsetof(crew_seat_cost, fresh_tokens) == 32, "crew_seat_cost.fresh_tokens is at 32");
_Static_assert(offsetof(crew_seat_cost, cache_read_tokens) == 40, "crew_seat_cost.cache_read_tokens is at 40");
_Static_assert(offsetof(crew_seat_cost, cache_write_short_tokens) == 48, "crew_seat_cost.cache_write_short_tokens is at 48");
_Static_assert(offsetof(crew_seat_cost, cache_write_long_tokens) == 56, "crew_seat_cost.cache_write_long_tokens is at 56");
_Static_assert(offsetof(crew_seat_cost, out_tokens) == 64, "crew_seat_cost.out_tokens is at 64");
_Static_assert(offsetof(crew_seat_cost, list_price) == 72, "crew_seat_cost.list_price is at 72");
_Static_assert(offsetof(crew_seat_cost, money_paid) == 80, "crew_seat_cost.money_paid is at 80");
_Static_assert(offsetof(crew_seat_cost, share_ppm) == 88, "crew_seat_cost.share_ppm is at 88");
_Static_assert(offsetof(crew_seat_cost, known) == 92, "crew_seat_cost.known is at 92");
_Static_assert(offsetof(crew_seat_cost, reserved) == 93, "crew_seat_cost.reserved is at 93");

_Static_assert(sizeof(crew_goal_priced) == 24, "crew_goal_priced is 24 bytes");
_Static_assert(offsetof(crew_goal_priced, goal) == 0, "crew_goal_priced.goal is at 0");
_Static_assert(offsetof(crew_goal_priced, person) == 8, "crew_goal_priced.person is at 8");
_Static_assert(offsetof(crew_goal_priced, price_ppm) == 16, "crew_goal_priced.price_ppm is at 16");
_Static_assert(offsetof(crew_goal_priced, reserved) == 20, "crew_goal_priced.reserved is at 20");

_Static_assert(sizeof(crew_goal_over) == 16, "crew_goal_over is 16 bytes");
_Static_assert(offsetof(crew_goal_over, goal) == 0, "crew_goal_over.goal is at 0");
_Static_assert(offsetof(crew_goal_over, used_ppm) == 8, "crew_goal_over.used_ppm is at 8");
_Static_assert(offsetof(crew_goal_over, price_ppm) == 12, "crew_goal_over.price_ppm is at 12");

_Static_assert(sizeof(crew_work_judged) == 32, "crew_work_judged is 32 bytes");
_Static_assert(offsetof(crew_work_judged, run) == 0, "crew_work_judged.run is at 0");
_Static_assert(offsetof(crew_work_judged, item) == 8, "crew_work_judged.item is at 8");
_Static_assert(offsetof(crew_work_judged, judging_run) == 16, "crew_work_judged.judging_run is at 16");
_Static_assert(offsetof(crew_work_judged, findings) == 24, "crew_work_judged.findings is at 24");
_Static_assert(offsetof(crew_work_judged, right) == 26, "crew_work_judged.right is at 26");
_Static_assert(offsetof(crew_work_judged, judge) == 28, "crew_work_judged.judge is at 28");
_Static_assert(offsetof(crew_work_judged, result) == 29, "crew_work_judged.result is at 29");
_Static_assert(offsetof(crew_work_judged, reserved) == 30, "crew_work_judged.reserved is at 30");

_Static_assert(sizeof(crew_exam_done) == 64, "crew_exam_done is 64 bytes");
_Static_assert(offsetof(crew_exam_done, exam_digest) == 0, "crew_exam_done.exam_digest is at 0");
_Static_assert(offsetof(crew_exam_done, tokens) == 32, "crew_exam_done.tokens is at 32");
_Static_assert(offsetof(crew_exam_done, list_price) == 40, "crew_exam_done.list_price is at 40");
_Static_assert(offsetof(crew_exam_done, seconds) == 48, "crew_exam_done.seconds is at 48");
_Static_assert(offsetof(crew_exam_done, right) == 52, "crew_exam_done.right is at 52");
_Static_assert(offsetof(crew_exam_done, asked) == 54, "crew_exam_done.asked is at 54");
_Static_assert(offsetof(crew_exam_done, job) == 56, "crew_exam_done.job is at 56");
_Static_assert(offsetof(crew_exam_done, program) == 57, "crew_exam_done.program is at 57");
_Static_assert(offsetof(crew_exam_done, effort) == 58, "crew_exam_done.effort is at 58");
_Static_assert(offsetof(crew_exam_done, vendor) == 59, "crew_exam_done.vendor is at 59");
_Static_assert(offsetof(crew_exam_done, model_bytes) == 60, "crew_exam_done.model_bytes is at 60");
_Static_assert(offsetof(crew_exam_done, reserved) == 62, "crew_exam_done.reserved is at 62");

_Static_assert(sizeof(crew_brief_given) == 64, "crew_brief_given is 64 bytes");
_Static_assert(offsetof(crew_brief_given, run) == 0, "crew_brief_given.run is at 0");
_Static_assert(offsetof(crew_brief_given, records) == 8, "crew_brief_given.records is at 8");
_Static_assert(offsetof(crew_brief_given, bytes) == 56, "crew_brief_given.bytes is at 56");
_Static_assert(offsetof(crew_brief_given, group) == 58, "crew_brief_given.group is at 58");
_Static_assert(offsetof(crew_brief_given, count) == 59, "crew_brief_given.count is at 59");
_Static_assert(offsetof(crew_brief_given, reserved) == 60, "crew_brief_given.reserved is at 60");

extern const ev_entry crew_seat_cost_entry;
extern const ev_entry crew_goal_priced_entry;
extern const ev_entry crew_goal_over_entry;
extern const ev_entry crew_work_judged_entry;
extern const ev_entry crew_exam_done_entry;
extern const ev_entry crew_brief_given_entry;

#endif
