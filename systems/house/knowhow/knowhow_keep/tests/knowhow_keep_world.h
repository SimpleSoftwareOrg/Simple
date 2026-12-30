#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_TESTS_KNOWHOW_KEEP_WORLD_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_TESTS_KNOWHOW_KEEP_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum {
    KNOWHOW_WORLD_OWNER = 1,
    KNOWHOW_WORLD_STAFF = 2,
    KNOWHOW_WORLD_INACTIVE = 3,
    KNOWHOW_WORLD_UNKNOWN = 9
};

extern const int64_t knowhow_world_time_us;

typedef struct knowhow_world {
    house_roles_book roles;
    knowhow_book book;
    knowhow_text text;
    knowhow_receipts receipts;
    knowhow_keep_scratch scratch;
} knowhow_world;

typedef struct knowhow_world_person {
    const char *name;
    const char *email;
    uint32_t number;
    bool active;
    uint8_t reserved[3];
} knowhow_world_person;

typedef struct knowhow_world_text_spec {
    const char *title;
    const char *body;
    const char *steps;
    const char *tags;
    uint32_t article;
    uint32_t version;
} knowhow_world_text_spec;

void knowhow_world_reset(knowhow_world *world);
void knowhow_world_add_person(knowhow_world *world, const knowhow_world_person *spec);
__attribute__((warn_unused_result)) knowhow_keep_article *knowhow_world_add_article(knowhow_world *world, uint32_t number, uint8_t access,
                                                   int64_t changed_us);
void knowhow_world_set_text(knowhow_world *world, const knowhow_world_text_spec *spec);
void knowhow_world_add_receipt(knowhow_world *world, uint32_t article, uint32_t version, uint32_t person);
__attribute__((warn_unused_result)) knowhow_keep_read knowhow_world_read(knowhow_world *world, uint32_t person, uint32_t article, uint8_t rows);
__attribute__((warn_unused_result)) bool knowhow_world_contains(const unsigned char *bytes, uint32_t length, const char *needle);
__attribute__((warn_unused_result)) core_str_t knowhow_world_cell(const rows_data *data, rows_place place, const char *name, char *digits);
__attribute__((warn_unused_result)) bool knowhow_world_cell_is(const rows_data *data, rows_place place, const char *name, const char *want);
__attribute__((warn_unused_result)) bool knowhow_world_open_clean(const rows_table *table, const unsigned char *bytes, uint32_t length, rows_data *data);
__attribute__((warn_unused_result)) const char *knowhow_world_row(const rows_table *table, const unsigned char *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool knowhow_world_same_bytes(const unsigned char *left, uint32_t left_len, const unsigned char *right,
                                 uint32_t right_len);

#endif
