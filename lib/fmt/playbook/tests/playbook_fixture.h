#ifndef LIB_FMT_PLAYBOOK_TESTS_PLAYBOOK_FIXTURE_H
#define LIB_FMT_PLAYBOOK_TESTS_PLAYBOOK_FIXTURE_H

#include "lib/fmt/playbook/playbook.h"

extern const char playbook_example_text[];
extern const size_t playbook_example_len;
extern const char playbook_minimal_text[];
extern const size_t playbook_minimal_len;
extern const char playbook_delta_text[];
extern const size_t playbook_delta_len;

__attribute__((warn_unused_result)) bool playbook_test_equal(const playbook_t *left, const playbook_t *right);
void playbook_put_line(core_buf_t *out, const char *line);
void playbook_put_rep(core_buf_t *out, char chr, size_t count);
void playbook_put_min_head(core_buf_t *out);
void playbook_put_min_tail(core_buf_t *out);

#endif
