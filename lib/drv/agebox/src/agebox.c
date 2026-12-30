#include <string.h>

#include "lib/drv/agebox/src/agebox_parts.h"

enum {
    AGEBOX_HEADER_BYTES = 22,
    AGEBOX_PREFIX_BYTES = 7,
    AGEBOX_OPENER_MIN = 8,
    AGEBOX_WORDS_AN_OPENER = 2
};

static const char agebox_header[] = "age-encryption.org/v1\n";
static const char agebox_prefix[] = "age1pq1";
static const char agebox_signs[] = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
static char agebox_flag_recipient[] = "-r";
static char agebox_flag_decrypt[] = "-d";
static char agebox_flag_identity[] = "-i";

void agebox_wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    if (cursor == NULL) {
        return;
    }
    for (size_t index = 0; index < len; index++) {
        cursor[index] = 0;
    }
}

static bool agebox_has_header(const void *bytes, size_t len) {
    return bytes != NULL && len >= AGEBOX_HEADER_BYTES && memcmp(bytes, agebox_header, AGEBOX_HEADER_BYTES) == 0;
}

static bool agebox_is_sign(char sign) {
    return sign != '\0' && strchr(agebox_signs, sign) != NULL;
}

static bool agebox_opener_good(core_str_t row) {
    if (row.ptr == NULL || row.len < AGEBOX_OPENER_MIN || row.len > AGEBOX_OPENER_BYTES) {
        return false;
    }
    if (memcmp(row.ptr, agebox_prefix, AGEBOX_PREFIX_BYTES) != 0) {
        return false;
    }
    for (size_t index = AGEBOX_PREFIX_BYTES; index < row.len; index++) {
        if (!agebox_is_sign(row.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool agebox_take_openers(agebox *box, const agebox_openers *openers) {
    if (openers == NULL || openers->rows == NULL || openers->count == 0u || openers->count > AGEBOX_OPENERS) {
        return false;
    }
    box->words[0] = box->program_path;
    for (uint32_t index = 0; index < openers->count; index++) {
        core_str_t row = openers->rows[index];
        if (!agebox_opener_good(row)) {
            return false;
        }
        memcpy(box->openers[index], row.ptr, row.len);
        box->openers[index][row.len] = '\0';
        box->words[1u + AGEBOX_WORDS_AN_OPENER * index] = agebox_flag_recipient;
        box->words[1u + AGEBOX_WORDS_AN_OPENER * index + 1u] = box->openers[index];
    }
    box->words[1u + AGEBOX_WORDS_AN_OPENER * openers->count] = NULL;
    return true;
}

static agebox_rc agebox_check_room(const agebox *box, agebox_room *room) {
    if (box == NULL || room == NULL || room->bytes == NULL || room->cap == 0u || !box->ready) {
        return AGEBOX_WRONG_CALL;
    }
    room->len = 0;
    return box->busy ? AGEBOX_BUSY : AGEBOX_OK;
}

static agebox_rc agebox_after(agebox *box, agebox_room *out, agebox_rc code, bool locking) {
    box->busy = false;
    agebox_wipe(box->work, sizeof box->work);
    if (locking && code == AGEBOX_OK && !agebox_has_header(out->bytes, out->len)) {
        code = AGEBOX_OTHER_FORM;
    }
    if (code != AGEBOX_OK) {
        agebox_wipe(out->bytes, out->len);
        out->len = 0;
    }
    return code;
}

static agebox_rc agebox_execute(agebox *box, core_str_t input, agebox_room *out, bool locking) {
    agebox_job job = {.words = box->words, .input = input, .output = out};
    agebox_rc code;
    box->busy = true;
    code = agebox_run(box, &job);
    return agebox_after(box, out, code, locking);
}

agebox_rc agebox_lock(agebox *box, core_str_t clear, const agebox_openers *openers, agebox_room *locked) {
    agebox_rc gate = agebox_check_room(box, locked);
    if (gate != AGEBOX_OK) {
        return gate;
    }
    if (clear.ptr == NULL && clear.len > 0u) {
        return AGEBOX_WRONG_CALL;
    }
    if (clear.len > AGEBOX_CLEAR_BYTES) {
        return AGEBOX_TOO_MUCH;
    }
    if (!agebox_take_openers(box, openers)) {
        return AGEBOX_BAD_OPENER;
    }
    return agebox_execute(box, clear, locked, true);
}

static void agebox_set_open_words(agebox *box) {
    enum { PROGRAM_AT, DECRYPT_AT, IDENTITY_AT, OWN_PATH_AT, END_AT };
    box->words[PROGRAM_AT] = box->program_path;
    box->words[DECRYPT_AT] = agebox_flag_decrypt;
    box->words[IDENTITY_AT] = agebox_flag_identity;
    box->words[OWN_PATH_AT] = box->own_path;
    box->words[END_AT] = NULL;
}

agebox_rc agebox_open(agebox *box, core_str_t locked, agebox_room *clear) {
    agebox_rc gate = agebox_check_room(box, clear);
    if (gate != AGEBOX_OK) {
        return gate;
    }
    if (locked.ptr == NULL && locked.len > 0u) {
        return AGEBOX_WRONG_CALL;
    }
    if (locked.len > AGEBOX_LOCKED_BYTES) {
        return AGEBOX_TOO_MUCH;
    }
    if (!agebox_has_header(locked.ptr, locked.len)) {
        return AGEBOX_OTHER_FORM;
    }
    agebox_set_open_words(box);
    return agebox_execute(box, locked, clear, false);
}
