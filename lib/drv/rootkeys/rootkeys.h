#ifndef LIB_DRV_ROOTKEYS_ROOTKEYS_H
#define LIB_DRV_ROOTKEYS_ROOTKEYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/rt/evcontract/evcontract.h"

enum { ROOT_KEYS_OTHER_PORTS = 4 };

extern const core_str_t root_keys_book_file;
extern const core_str_t root_keys_new_file;

typedef struct root_keys_lines {
    core_str_t dir;
    core_str_t port;
    core_str_t origin;
    core_str_t audience;
} root_keys_lines;

typedef struct root_keys_around {
    const char *data_dir;
    core_str_t issuer;
    core_str_t audience;
    uint16_t ports[ROOT_KEYS_OTHER_PORTS];
} root_keys_around;

typedef struct root_keys_verdict {
    const char *problem;
    uint16_t port;
    bool dir_usable;
    uint8_t reserved[5];
} root_keys_verdict;

__attribute__((warn_unused_result)) bool root_keys_dir_apart(core_str_t dir, core_str_t data_dir);
__attribute__((warn_unused_result)) root_keys_verdict root_keys_judge(const root_keys_lines *lines, const root_keys_around *around);

void root_keys_take(const root_crew *crew, const root_key_page *page, const ev_application *application);
void root_keys_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count);
void root_keys_start(const root_crew *crew, const signin_store *(*signin_keys)(void *context));
void root_keys_clear(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_keys_retry(root_memory *memory);
void root_keys_end(const root_crew *crew);

#endif
