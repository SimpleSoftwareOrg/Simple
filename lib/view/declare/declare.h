#ifndef LIB_VIEW_DECLARE_DECLARE_H
#define LIB_VIEW_DECLARE_DECLARE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

enum { DECLARE_READ_ONLY = 1, DECLARE_DESTRUCTIVE = 2, DECLARE_IDEMPOTENT = 4 };

typedef struct declare_tool {
    const char *name;
    const char *title;
    const char *description;
    const char *schema;
    uint8_t annotations;
    uint8_t reserved[7];
    const char *digest;
} declare_tool;

typedef struct declare_family {
    const char *name;
    const char *title;
    const char *summary;
    uint16_t order;
    uint16_t reserved[3];
} declare_family;

typedef struct declare_action {
    const char *family;
    const char *name;
    const char *summary;
    const char *tool;
} declare_action;

typedef struct declare_server {
    const char *name;
    const char *version;
    const char *instructions;
    const char *service_email;
    const char *service_name;
    const char *const *service_tools;
    const char *const *desk_tools;
    const char *const *inbox_tools;
    const char *const *audited_refusal_tools;
    uint8_t has_directory;
    uint8_t service_tool_count;
    uint8_t desk_tool_count;
    uint8_t inbox_tool_count;
    uint8_t audited_refusal_tool_count;
    uint8_t reserved[3];
} declare_server;

typedef struct declare_endpoint {
    const char *path;
    uint8_t verbs;
    uint8_t serve;
    uint16_t order;
    uint8_t reserved[4];
} declare_endpoint;

typedef struct declare_table {
    const declare_tool *tools;
    const declare_family *families;
    const declare_action *actions;
    const declare_server *server;
    const declare_endpoint *endpoints;
    uint16_t tool_count;
    uint16_t family_count;
    uint16_t action_count;
    uint16_t endpoint_count;
} declare_table;

typedef struct declare_ref {
    uint8_t row_kind;
    uint8_t reserved;
    uint16_t row;
} declare_ref;

typedef struct declare_view {
    core_str_t texts[5];
    uint16_t order;
    uint8_t annotations;
    uint8_t has_directory;
    uint8_t verbs;
    uint8_t serve;
    uint16_t reserved;
} declare_view;

typedef enum {
    DECLARE_FINE = 0,
    DECLARE_E_COUNT,
    DECLARE_E_TEXT,
    DECLARE_E_WIRE,
    DECLARE_E_TWICE,
    DECLARE_E_SHARED,
    DECLARE_E_UNRUN,
    DECLARE_E_LIST
} declare_problem;

__attribute__((warn_unused_result)) declare_problem declare_table_check(const declare_table *table);
__attribute__((warn_unused_result)) uint32_t declare_wire_bytes(const declare_table *table, declare_ref ref);
__attribute__((warn_unused_result)) uint32_t declare_wire_write(const declare_table *table, declare_ref ref, unsigned char *wire, uint32_t capacity);
__attribute__((warn_unused_result)) bool declare_wire_read(const unsigned char *wire, uint32_t bytes, uint8_t row_kind, declare_view *view);
void declare_wire_hash(const unsigned char *wire, uint32_t bytes, unsigned char *hash);
__attribute__((warn_unused_result)) bool declare_service_may(const declare_table *table, core_str_t tool);
__attribute__((warn_unused_result)) bool declare_service_may_as(const declare_table *table, uint8_t caller, core_str_t tool);
__attribute__((warn_unused_result)) bool declare_service_system_refuses(const declare_table *table, core_str_t tool);
__attribute__((warn_unused_result)) bool declare_digest_is(const declare_table *table, declare_ref ref, const unsigned char *hash);

enum { DECLARE_TABLES_MAX = 80, DECLARE_TABLE_TOOLS_MAX = CALL_TOOL_MAX + 1 };

typedef struct declare_clash {
    uint16_t first_table;
    uint16_t first_row;
    uint16_t second_table;
    uint16_t second_row;
} declare_clash;

__attribute__((warn_unused_result)) declare_problem declare_tables_check(const declare_table *const *tables, uint16_t count, declare_clash *clash);
__attribute__((warn_unused_result)) uint32_t declare_tables_list_bytes(const declare_table *const *tables, uint16_t count);

#endif
