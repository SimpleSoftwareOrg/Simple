#ifndef SYSTEMS_FACTORY_CREW_WORK_MARKS_TESTS_MARKS_BENCH_H
#define SYSTEMS_FACTORY_CREW_WORK_MARKS_TESTS_MARKS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/factory_crew/work/marks/marks.h"

enum { MARKS_BENCH_OWNER = 1, MARKS_BENCH_SECOND = 2, MARKS_BENCH_STRANGER = 9 };

enum { MARKS_BENCH_SECOND_US = 1000000 };

static const int64_t MARKS_BENCH_DAY_US = INT64_C(86400000000);
static const int64_t MARKS_BENCH_TRIAL_US = INT64_C(1209600000000);

typedef struct marks_bench_role_req {
    uint64_t person;
    uint64_t exam;
    uint8_t caller;
    uint8_t job;
    uint8_t work_class;
    uint8_t rung;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
    uint8_t reserved;
    const char *model;
} marks_bench_role_req;

typedef struct marks_bench_cost_req {
    uint64_t run;
    uint64_t item;
    uint64_t list_price;
    uint32_t share_ppm;
    uint8_t known;
    uint8_t reserved[3];
} marks_bench_cost_req;

__attribute__((warn_unused_result)) bool marks_bench_open(void);
__attribute__((warn_unused_result)) const marks_book *marks_bench_book(void);
__attribute__((warn_unused_result)) int64_t marks_bench_now(void);
void marks_bench_pass_us(int64_t delta_us);
void marks_bench_pass_days(uint32_t days);
void marks_bench_lose_time(void);
void marks_bench_set_time(int64_t time_us);

__attribute__((warn_unused_result)) uint64_t marks_bench_next_seq(void);
__attribute__((warn_unused_result)) marks_key marks_bench_key(uint8_t job, uint8_t work_class, const char *model);
__attribute__((warn_unused_result)) uint64_t marks_bench_pack_role(const marks_bench_role_req *req);
__attribute__((warn_unused_result)) uint8_t marks_bench_ask_raw(const crew_asked *asked, const unsigned char *text, uint32_t len, uint64_t *made);
__attribute__((warn_unused_result)) uint8_t marks_bench_ask_exam(uint64_t person, uint8_t caller, const char *row, uint64_t *made);
__attribute__((warn_unused_result)) uint8_t marks_bench_ask_role(const marks_bench_role_req *req, uint64_t *made);
__attribute__((warn_unused_result)) uint64_t marks_bench_give_seat(uint64_t item, uint8_t job, uint8_t work_class, const char *model);
__attribute__((warn_unused_result)) bool marks_bench_end_seat(uint64_t run, uint8_t verdict, uint8_t item_end);
__attribute__((warn_unused_result)) bool marks_bench_cost(const marks_bench_cost_req *req);
__attribute__((warn_unused_result)) bool marks_bench_judge(const crew_work_judged *event);
__attribute__((warn_unused_result)) bool marks_bench_raw_exam_done(const crew_exam_done *event, const char *model);
__attribute__((warn_unused_result)) bool marks_bench_raw_role_set(const crew_role_set *event, const char *model);
__attribute__((warn_unused_result)) bool marks_bench_land_accepted(uint64_t item, uint8_t job, uint8_t work_class, const char *model);

__attribute__((warn_unused_result)) bool marks_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t marks_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t marks_bench_outputs(void);
__attribute__((warn_unused_result)) bool marks_bench_folds_again(void);

#endif
