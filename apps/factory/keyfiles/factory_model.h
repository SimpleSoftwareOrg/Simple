#ifndef APPS_FACTORY_KEYFILES_FACTORY_MODEL_H
#define APPS_FACTORY_KEYFILES_FACTORY_MODEL_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"

enum {
    FACTORY_MODEL_KEY_MIN = 8,
    FACTORY_MODEL_KEY_MAX = 4096,
    FACTORY_MODEL_READ_MAX = FACTORY_MODEL_KEY_MAX + 2,
    FACTORY_MODEL_HEX_MAX = FACTORY_MODEL_KEY_MAX + FACTORY_MODEL_KEY_MAX,
    FACTORY_MODEL_PATH_MAX = 1024,
    FACTORY_MODEL_MODE_ALLOWED = 0600,
    FACTORY_MODEL_MODE_BITS = 07777,
    FACTORY_MODEL_FIRST_BYTE = 0x21,
    FACTORY_MODEL_LAST_BYTE = 0x7E
};

typedef enum {
    FACTORY_MODEL_OK = 0,
    FACTORY_MODEL_NONE,
    FACTORY_MODEL_BAD_PATH,
    FACTORY_MODEL_UNREADABLE,
    FACTORY_MODEL_WIDE,
    FACTORY_MODEL_BAD_KEY
} factory_model_rc;

typedef struct factory_model_sys {
    int64_t (*open_read)(void *ctx, const char *path);
    int64_t (*mode_of)(void *ctx, int64_t descriptor);
    int64_t (*read)(void *ctx, int64_t descriptor, void *bytes, size_t len);
    void (*close)(void *ctx, int64_t descriptor);
} factory_model_sys;

typedef struct factory_model_port {
    const factory_model_sys *sys;
    void *ctx;
} factory_model_port;

typedef struct factory_model_scratch {
    char key[FACTORY_MODEL_READ_MAX];
    char hex[FACTORY_MODEL_HEX_MAX];
} factory_model_scratch;

extern const factory_model_sys factory_model_sys_libc;

__attribute__((warn_unused_result)) factory_model_rc factory_model_path(core_str_t value, char *path);
__attribute__((warn_unused_result)) factory_model_rc factory_model_index(const factory_model_port *port, const char *path, cred_index *echo,
                                                                         factory_model_scratch *scratch);
__attribute__((warn_unused_result)) factory_model_rc factory_model_check(const factory_model_port *port, const char *path, factory_model_scratch *scratch);
__attribute__((warn_unused_result)) factory_model_rc factory_model_login(const factory_model_port *port, const char *path);
__attribute__((warn_unused_result)) const char *factory_model_text(factory_model_rc result);

#endif
