#ifndef LIB_FMT_HTTPROUTE_TESTS_ROUTEKIT_H
#define LIB_FMT_HTTPROUTE_TESTS_ROUTEKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httpsrv/httpsrv.h"

enum { ROUTEKIT_SERVED = 0, ROUTEKIT_UNPARSED = 599, ROUTEKIT_POST_ONLY = 1 };

typedef struct routekit_rules {
    const core_str_t *origins;
    uint8_t origin_count;
    const httproute_table *table;
} routekit_rules;

__attribute__((warn_unused_result)) routekit_rules routekit_today(void);
__attribute__((warn_unused_result)) const httproute_table *routekit_mcp_table(void);
__attribute__((warn_unused_result)) const char *routekit_request(const char *method, const char *target, const char *headers);
__attribute__((warn_unused_result)) const char *routekit_post(const char *headers);
__attribute__((warn_unused_result)) const httpsrv_req_t *routekit_parse(const char *raw);
__attribute__((warn_unused_result)) uint16_t routekit_decide(const routekit_rules *rules, const char *raw);
__attribute__((warn_unused_result)) uint16_t routekit_last_row(void);
__attribute__((warn_unused_result)) core_str_t routekit_written(uint16_t status, uint8_t allow_verbs);
__attribute__((warn_unused_result)) core_str_t routekit_json_written(uint16_t status, core_str_t body);
__attribute__((warn_unused_result)) core_str_t routekit_frame_method(const char *raw);
__attribute__((warn_unused_result)) bool routekit_is(core_str_t text, const char *want);

#endif
