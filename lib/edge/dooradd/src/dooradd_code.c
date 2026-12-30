#include <string.h>

#include "lib/base/core/units.h"
#include "lib/edge/dooradd/src/dooradd_internal.h"

enum { CODE_BYTES = 5, BYTE_BITS = 8, SIGN_BITS = 5, SIGN_MASK = 31, SMALL_BIT = 0x20 };

static const char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
static void *(*const volatile wipe_with)(void *, int, size_t) = memset;
static const int64_t code_us = (int64_t)DOORADD_CODE_MINUTES * CORE_SECONDS_PER_MINUTE * CORE_MICROS_PER_SECOND;

_Static_assert(sizeof alphabet == SIGN_MASK + 2, "a sign of the code holds 5 bits");
_Static_assert(CODE_BYTES * BYTE_BITS == DOORADD_CODE_SIGNS * SIGN_BITS, "the code holds 40 bits");

void dooradd_code_end(dooradd_memory *memory) {
    uint64_t number = memory->code.number;
    (void)wipe_with(&memory->code, 0, sizeof memory->code);
    memory->code.number = number;
}

static void signs_drawn(const uint8_t *random, char signs[DOORADD_CODE_SIGNS]) {
    uint64_t bits = 0;
    for (size_t index = 0; index < CODE_BYTES; index++) {
        bits = bits << BYTE_BITS | random[index];
    }
    for (size_t place = DOORADD_CODE_SIGNS; place > 0; place--) {
        signs[place - 1u] = alphabet[bits & SIGN_MASK];
        bits >>= SIGN_BITS;
    }
}

static uint16_t address_marked(dooradd_job *job, core_str_t address) {
    if (dooradd_marked(job, address)) {
        return DOORTALK_GOOD;
    }
    return dooradd_address_whole(core_str_trim(address)) ? DOORTALK_NOT_NOW : DOORTALK_NOT_ACCEPTED;
}

static bool address_listed(const dooradd_job *job) {
    return people_on_the_list(job->setup->owners, dooradd_mark(job));
}

static bool rescue_found(const dooradd_job *job) {
    const people_person *member = address_listed(job) ? dooradd_person_marked(job) : NULL;
    return member != NULL && member->owner != 0u;
}

static dooradd_code_answer rescue_allowed(dooradd_job *job, core_str_t address) {
    uint16_t status = address_marked(job, address);
    if (status == DOORTALK_NOT_NOW) {
        return DOORADD_NOT_NOW;
    }
    return status == DOORTALK_GOOD && rescue_found(job) ? DOORADD_CODE_MADE : DOORADD_NO_SUCH_OWNER;
}

static dooradd_code_answer code_allowed(dooradd_job *job, core_str_t rescue) {
    if (rescue.len > 0) {
        return rescue_allowed(job, rescue);
    }
    if (job->memory->given.owner_made || dooradd_owner_can_sign_in(job->setup)) {
        return DOORADD_HAS_AN_OWNER;
    }
    return DOORADD_CODE_MADE;
}

static void code_opened(dooradd_job *job, const dooradd_wish *wish) {
    dooradd_code *code = &job->memory->code;
    dooradd_code_end(job->memory);
    signs_drawn(wish->random, code->signs);
    code->number++;
    code->until_us = wish->now_us > INT64_MAX - code_us ? INT64_MAX : wish->now_us + code_us;
    code->rescue = wish->rescue.len > 0;
    code->alive = true;
    if (code->rescue) {
        memcpy(code->address_digest, dooradd_mark(job).digest, sizeof code->address_digest);
    }
}

dooradd_code_answer dooradd_code_make(const dooradd_setup *setup, const dooradd_wish *wish, dooradd_memory *memory,
                                      char signs[DOORADD_CODE_SIGNS + 1]) {
    doortalk_request request = {.random = wish->random, .now_us = wish->now_us};
    dooradd_job job = {.setup = setup, .request = &request, .memory = memory};
    dooradd_code_answer answer;
    memset(signs, 0, DOORADD_CODE_SIGNS + 1);
    if (!dooradd_job_open(&job)) {
        return DOORADD_NOT_NOW;
    }
    answer = code_allowed(&job, wish->rescue);
    if (answer == DOORADD_CODE_MADE) {
        code_opened(&job, wish);
        memcpy(signs, memory->code.signs, DOORADD_CODE_SIGNS);
    }
    dooradd_job_close(&job);
    return answer;
}

static bool code_alive(dooradd_job *job) {
    const dooradd_code *code = &job->memory->code;
    int64_t now_us = job->request->now_us;
    if (code->alive && now_us < code->until_us && code->until_us - now_us <= code_us) {
        return true;
    }
    dooradd_code_end(job->memory);
    return false;
}

static uint32_t large_letter(uint8_t sign) {
    bool small = sign >= 'a' && sign <= 'z';
    return small ? sign ^ (uint32_t)SMALL_BIT : sign;
}

static bool signs_same(const dooradd_code *code, core_str_t signs) {
    const uint8_t *given = (const uint8_t *)signs.ptr;
    const uint8_t *wanted = (const uint8_t *)code->signs;
    uint32_t difference = 0;
    if (signs.len != sizeof code->signs) {
        return false;
    }
    for (size_t index = 0; index < sizeof code->signs; index++) {
        difference |= large_letter(given[index]) ^ wanted[index];
    }
    return difference == 0u;
}

static bool nobody_else_owns(const dooradd_job *job) {
    const people_person *member = dooradd_person_marked(job);
    return people_owner_count(job->setup->members) == 0u || (member != NULL && member->owner != 0u);
}

static bool address_fits(const dooradd_job *job) {
    const dooradd_code *code = &job->memory->code;
    if (!address_listed(job) || !nobody_else_owns(job)) {
        return false;
    }
    return !code->rescue || memcmp(code->address_digest, dooradd_mark(job).digest, sizeof code->address_digest) == 0;
}

static void code_wrong(dooradd_memory *memory) {
    memory->code.wrong++;
    if (memory->code.wrong >= DOORADD_CODE_TRIES) {
        dooradd_code_end(memory);
    }
}

uint16_t dooradd_code_good(dooradd_job *job, core_str_t address, core_str_t signs) {
    uint16_t status;
    bool same;
    if (!dooradd_code_still(job)) {
        return DOORTALK_NOT_ACCEPTED;
    }
    status = address_marked(job, address);
    if (status == DOORTALK_NOT_NOW) {
        return status;
    }
    same = signs_same(&job->memory->code, signs);
    if (status != DOORTALK_GOOD || !address_fits(job) || !same) {
        code_wrong(job->memory);
        return DOORTALK_NOT_ACCEPTED;
    }
    return DOORTALK_GOOD;
}

bool dooradd_code_still(dooradd_job *job) {
    if (!code_alive(job)) {
        return false;
    }
    if (!job->memory->code.rescue && (job->memory->given.owner_made || dooradd_owner_can_sign_in(job->setup))) {
        dooradd_code_end(job->memory);
        return false;
    }
    return true;
}
