#ifndef LIB_FMT_DESKPLAN_TESTS_DESKPLAN_FIXTURE_H
#define LIB_FMT_DESKPLAN_TESTS_DESKPLAN_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/deskplan/deskplan.h"

extern const char deskplan_example_text[];
extern const size_t deskplan_example_len;

extern const char deskplan_minimal_create[];
extern const size_t deskplan_minimal_create_len;

extern const char deskplan_minimal_prepare[];
extern const size_t deskplan_minimal_prepare_len;

extern const char deskplan_minimal_submit[];
extern const size_t deskplan_minimal_submit_len;

extern const char deskplan_minimal_check_live[];
extern const size_t deskplan_minimal_check_live_len;

extern const char deskplan_minimal_check_signed[];
extern const size_t deskplan_minimal_check_signed_len;

void deskplan_put_line(core_buf_t *buf, const char *line);
void deskplan_put_rep(core_buf_t *buf, char byte_val, size_t count);
void deskplan_put_create_head(core_buf_t *buf);
void deskplan_put_create_tail(core_buf_t *buf);
__attribute__((warn_unused_result)) bool deskplan_test_equal(const deskplan_t *left, const deskplan_t *right);

#endif
