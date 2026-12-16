#ifndef SYSTEMS_HOUSE_CASES_CASES_EXPORT_TESTS_CASES_EXPORT_BENCH_H
#define SYSTEMS_HOUSE_CASES_CASES_EXPORT_TESTS_CASES_EXPORT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/house/cases/cases_export/cases_export.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum { EXPORT_STARTS = 3, EXPORT_CASE = 500, EXPORT_OWNER = 1, EXPORT_STAFF = 2, EXPORT_SECOND = 3, EXPORT_CONN = 77 };

extern const int64_t export_time_us;

bool export_reset(void);
void export_at(int64_t time_us);
void export_case_open(uint32_t case_id);
void export_call(const call_request *call, const char *arguments);
void export_ask(uint32_t case_id, uint32_t person);
void export_ready(uint32_t case_id, uint32_t person);
void export_written_as(uint64_t stream, uint8_t outcome);
void export_owners(bool first, bool second);
void export_erase(uint32_t target, uint8_t target_kind);
void export_tick(int64_t time_us);
void export_start(void);
uint64_t export_stream(void);
uint32_t export_count(uint16_t kind);
bool export_output(uint16_t kind, void *fixed, uint32_t bytes);
const char *export_reply(void);
const cases_export_book *export_book(void);
bool export_replay(void);

#endif
