#ifndef LIB_VIEW_SERVED_TESTS_KIT_H
#define LIB_VIEW_SERVED_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/served/served.h"

typedef struct kit_tool {
    const char *name;
    uint8_t system;
    uint8_t slot;
    uint16_t row;
} kit_tool;

typedef struct kit_action {
    const char *family;
    const char *name;
    const char *tool;
} kit_action;

void served_kit_reset(void);
void kit_shop(void);
__attribute__((warn_unused_result)) endpoints_state *kit_table(void);
void kit_add_tool(kit_tool row);
void kit_add_family(const char *name, uint16_t order);
void kit_add_action(kit_action row);
__attribute__((warn_unused_result)) bool served_kit_build(uint32_t systems, uint16_t actions);
__attribute__((warn_unused_result)) served_list kit_list(void);
__attribute__((warn_unused_result)) const mcp_server_t *kit_server(void);

#endif
