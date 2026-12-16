#ifndef TOOLS_E2E_CASE_TESTS_CASEKIT_H
#define TOOLS_E2E_CASE_TESTS_CASEKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/e2e/case/case.h"

enum { CASEKIT_WHY_BYTES = 1024, CASEKIT_OUT_BYTES = 65536 };

case_rc casekit_read(const char *text);
case_rc casekit_read_bytes(const char *bytes, uint32_t len);
case_file *casekit_file(void);
const case_step *casekit_step(uint32_t index);
const char *casekit_why(void);
bool casekit_text_is(case_span span, const char *expected);
char *casekit_room(void);
core_buf_t *casekit_out(void);
const char *casekit_out_text(void);

#endif
