#include <asm/fcntl.h>
#include <string.h>

#include "lib/drv/agebox/src/agebox_parts.h"
#include "mbedtls/sha256.h"

enum { AGEBOX_SHA256_NOT_224 = 0 };

static bool agebox_copy_path(char out[AGEBOX_PATH_BYTES], const char *src) {
    size_t len = 0;
    if (src == NULL || src[0] != '/') {
        return false;
    }
    while (len < AGEBOX_PATH_BYTES && src[len] != '\0') {
        len++;
    }
    if (len == 0u || len >= AGEBOX_PATH_BYTES) {
        return false;
    }
    memcpy(out, src, len + 1u);
    return true;
}

static bool agebox_config_good(const agebox_config *config) {
    if (config->sys == NULL || config->sys->open == NULL || config->sys->read == NULL || config->sys->close == NULL) {
        return false;
    }
    return config->clock.ops != NULL && config->clock.ops->now_ms != NULL && config->pause != NULL && config->pause->pause != NULL;
}

static bool agebox_same_digest(const uint8_t left[AGEBOX_DIGEST_BYTES], const uint8_t right[AGEBOX_DIGEST_BYTES]) {
    uint32_t diff = 0;
    for (size_t index = 0; index < AGEBOX_DIGEST_BYTES; index++) {
        diff |= (uint32_t)left[index] ^ (uint32_t)right[index];
    }
    return diff == 0u;
}

static bool agebox_hash_stream(agebox *box, int32_t descriptor, mbedtls_sha256_context *whole) {
    uint64_t total = 0;
    for (;;) {
        int64_t got = box->config.sys->read(box->config.sys_context, descriptor, box->work, sizeof box->work);
        if (got < 0) {
            return false;
        }
        if (got == 0) {
            return total > 0u;
        }
        if ((uint64_t)got > AGEBOX_PROGRAM_BYTES - total) {
            return false;
        }
        if (mbedtls_sha256_update(whole, box->work, (size_t)got) != 0) {
            return false;
        }
        total += (uint64_t)got;
    }
}

static bool agebox_digest_matches(agebox *box, int32_t descriptor) {
    uint8_t found[AGEBOX_DIGEST_BYTES] = {0};
    mbedtls_sha256_context whole;
    bool matched = false;
    mbedtls_sha256_init(&whole);
    if (mbedtls_sha256_starts(&whole, AGEBOX_SHA256_NOT_224) == 0 && agebox_hash_stream(box, descriptor, &whole)) {
        matched = mbedtls_sha256_finish(&whole, found) == 0 && agebox_same_digest(found, box->config.digest);
    }
    mbedtls_sha256_free(&whole);
    agebox_wipe(box->work, sizeof box->work);
    return matched;
}

static agebox_rc agebox_check_program(agebox *box) {
    int32_t descriptor = -1;
    int64_t opened = box->config.sys->open(box->config.sys_context, box->program_path, O_RDONLY | O_CLOEXEC, 0);
    bool good = false;
    if (opened < 0) {
        return AGEBOX_OTHER_PROGRAM;
    }
    if (pproc_int32_of(opened, &descriptor)) {
        good = agebox_digest_matches(box, descriptor);
    }
    (void)box->config.sys->close(box->config.sys_context, opened);
    return good ? AGEBOX_OK : AGEBOX_OTHER_PROGRAM;
}

static bool agebox_copy_paths(agebox *box, const agebox_config *config) {
    if (!agebox_copy_path(box->program_path, config->program)) {
        return false;
    }
    if (!agebox_copy_path(box->own_path, config->own_opener)) {
        return false;
    }
    return agebox_copy_path(box->folder_path, config->folder);
}

agebox_rc agebox_init(agebox *box, const agebox_config *config) {
    if (box == NULL || config == NULL) {
        return AGEBOX_WRONG_CALL;
    }
    box->ready = false;
    box->busy = false;
    if (!agebox_config_good(config) || !agebox_copy_paths(box, config)) {
        return AGEBOX_WRONG_CALL;
    }
    box->config = *config;
    if (!pproc_init(&box->program, config->sys, config->sys_context)) {
        return AGEBOX_WRONG_CALL;
    }
    if (agebox_check_program(box) != AGEBOX_OK) {
        return AGEBOX_OTHER_PROGRAM;
    }
    box->ready = true;
    return AGEBOX_OK;
}
