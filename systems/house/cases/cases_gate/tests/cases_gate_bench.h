#ifndef SYSTEMS_HOUSE_CASES_CASES_GATE_TESTS_CASES_GATE_BENCH_H
#define SYSTEMS_HOUSE_CASES_CASES_GATE_TESTS_CASES_GATE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/house/cases/cases_gate/cases_gate.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum { GATE_STARTS = 3, GATE_CASE = 500, GATE_OTHER_CASE = 501 };

enum { GATE_OWNER = 1, GATE_STAFF = 2, GATE_GONE = 3, GATE_VIEWER = 4, GATE_TWIN = 5, GATE_TWIN_TOO = 6 };

extern const int64_t gate_time_us;
extern const char *const gate_emails[7];

__attribute__((warn_unused_result)) bool gate_reset(void);
void gate_at(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc gate_fold(uint16_t kind, const void *payload, uint32_t bytes);
void gate_grant(uint32_t case_id, uint32_t person, uint8_t level, int32_t end_day);
void gate_erase(uint32_t case_id);
void gate_send(const upload_asked *asked, const char *email);
void gate_ask(uint8_t route, uint32_t number, const char *email);
void gate_open(uint32_t case_id, uint64_t bytes, uint8_t kind, const char *email);
void gate_store(uint32_t upload, uint64_t bytes, uint8_t type, uint8_t outcome);
void gate_finish(const upload_finished *finished);
void gate_deliver(uint16_t kind, const void *fixed, uint32_t bytes);
__attribute__((warn_unused_result)) uint64_t gate_permit(uint32_t media, uint32_t person);
__attribute__((warn_unused_result)) bool gate_output(uint16_t kind, void *fixed, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t gate_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t gate_status(void);
__attribute__((warn_unused_result)) uint32_t gate_why(void);
__attribute__((warn_unused_result)) uint32_t gate_upload(uint32_t person, uint64_t bytes);
__attribute__((warn_unused_result)) uint32_t gate_item(uint32_t person);
__attribute__((warn_unused_result)) const cases_media_desk *gate_desk(void);
__attribute__((warn_unused_result)) uint32_t gate_fate(void);
__attribute__((warn_unused_result)) bool gate_replay(void);
__attribute__((warn_unused_result)) uint32_t gate_log_bytes(void);
void gate_sent(uint64_t conn, uint64_t bytes);

#endif
