#ifndef LIB_DRV_ROOTSETUP_ROOTSETTING_H
#define LIB_DRV_ROOTSETUP_ROOTSETTING_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/secrets/secrets.h"

enum { ROOT_SETTINGS = 6, ROOT_SETTING_BYTES = 1024 };

typedef enum { ROOT_SETTING_SAME = 0, ROOT_SETTING_POST, ROOT_SETTING_REFUSED } root_setting_verdict;

typedef struct root_setting_job {
    const secrets *store;
    const void *state;
    unsigned char *payload;
    char *problem;
    uint32_t capacity;
    uint32_t length;
    uint32_t problem_bytes;
    uint8_t reserved[4];
} root_setting_job;

typedef uint8_t (*root_setting_fn)(root_setting_job *job);

typedef struct root_setting {
    root_setting_fn make;
    const char *selector;
    uint32_t state_bytes;
    uint16_t system;
    uint16_t kind;
} root_setting;

typedef bool (*root_wanted_fn)(const void *state, uint32_t row, blobs_wanted *wanted);

typedef struct root_kept {
    const char *selector;
    root_wanted_fn wanted;
    uint32_t state_bytes;
    uint32_t rows;
} root_kept;

#endif
