#ifndef APPS_FACTORY_CHECK_TESTS_CHECK_PLANT_H
#define APPS_FACTORY_CHECK_TESTS_CHECK_PLANT_H

#include "apps/factory/check/check.h"

enum { CHECK_PLANT_FOLDER = 256, CHECK_PLANT_NAME = 48 };

typedef struct check_plant {
    char folder[CHECK_PLANT_FOLDER];
    char blobs[CHECK_PLANT_FOLDER];
} check_plant;

typedef struct check_plant_file {
    const evhost_config *host;
    const evhost_input *inputs;
    uint32_t input_count;
} check_plant_file;

extern const evhost_input check_plant_press;
extern const evhost_input check_plant_new;

__attribute__((warn_unused_result)) const evhost_config *check_plant_other_field(void);
__attribute__((warn_unused_result)) const evhost_config *check_plant_new_kind(void);
__attribute__((warn_unused_result)) const evhost_config *check_plant_text(uint32_t bytes);
__attribute__((warn_unused_result)) const evhost_config *check_plant_asks_blob(void);
__attribute__((warn_unused_result)) bool check_plant_has_blobs(const check_plant *plant);
__attribute__((warn_unused_result)) bool check_plant_cut(const check_plant *plant, uint32_t bytes);
__attribute__((warn_unused_result)) bool check_plant_begin(check_plant *plant);
__attribute__((warn_unused_result)) bool check_plant_record(const check_plant *plant, const check_plant_file *file);
__attribute__((warn_unused_result)) bool check_plant_blob(const check_plant *plant, const char *name, const char *text);

#endif
