#include "lib/sim/passkeysim/passkeysim.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/passkeysim/src/passkeysim_internal.h"

static void fill(simrng_t *random, uint8_t *bytes, size_t size) {
    ports_random_t port = simrng_port(random);
    (void)port.ops->fill(port.ctx, bytes, size);
}

void passkeysim_init(passkeysim *sim, uint64_t seed) {
    memset(sim, 0, sizeof *sim);
    simrng_seed(&sim->random, seed);
}

passkeysim_code passkeysim_add(passkeysim *sim, passkeysim_kind kind, size_t *device) {
    passkeysim_device *added;
    if (sim == NULL || device == NULL || (kind != PASSKEYSIM_SYNCED && kind != PASSKEYSIM_SINGLE)) {
        return PASSKEYSIM_E_ARG;
    }
    if (sim->device_count == PASSKEYSIM_DEVICES) {
        return PASSKEYSIM_E_FULL;
    }
    *device = sim->device_count;
    sim->device_count++;
    added = &sim->devices[*device];
    added->kind = kind;
    fill(&sim->random, added->model, sizeof added->model);
    return PASSKEYSIM_OK;
}

static bool text_ok(core_str_t text) {
    return text.ptr != NULL && text.len > 0;
}

static bool request_ok(const passkeysim_request *request) {
    return text_ok(request->address) && text_ok(request->origin) && request->challenge != NULL &&
           request->challenge_size > 0 && request->challenge_size <= PASSKEYSIM_CHALLENGE_MAX &&
           request->fault < PASSKEYSIM_FAULTS;
}

static bool arguments_ok(const passkeysim *sim, size_t device, const passkeysim_request *request,
                         const passkeysim_answer *answer) {
    return sim != NULL && device < sim->device_count && request != NULL && answer != NULL && request_ok(request);
}

static bool fault_shows(const passkeysim_device *device, const passkeysim_request *request, bool new_key) {
    switch (request->fault) {
    case PASSKEYSIM_OLD_CHALLENGE:
        return device->challenge_size > 0 &&
               (device->challenge_size != request->challenge_size ||
                memcmp(device->challenge, request->challenge, request->challenge_size) != 0);
    case PASSKEYSIM_COUNTER_STILL:
        return !new_key && device->kind == PASSKEYSIM_SINGLE;
    case PASSKEYSIM_SIGNATURE_BIT:
        return !new_key;
    default:
        return true;
    }
}

static void count_up(passkeysim_call *call) {
    if (call->device->kind == PASSKEYSIM_SINGLE && call->request->fault != PASSKEYSIM_COUNTER_STILL) {
        call->key.counter++;
    }
}

static void keep_challenge(passkeysim_device *device, const passkeysim_request *request) {
    memcpy(device->challenge, request->challenge, request->challenge_size);
    device->challenge_size = request->challenge_size;
}

static passkeysim_code make_key(passkeysim_call *call) {
    core_str_t address = call->request->address;
    if (!sha256_of(address.ptr, address.len, call->key.address_hash) || !passkeysim_curve_make(call)) {
        return PASSKEYSIM_E_CRYPTO;
    }
    fill(&call->random, call->key.id, sizeof call->key.id);
    return PASSKEYSIM_OK;
}

static passkeysim_code sign(passkeysim_call *call) {
    if (!passkeysim_digest_write(call) || !passkeysim_curve_sign(call)) {
        return PASSKEYSIM_E_CRYPTO;
    }
    if (call->request->fault == PASSKEYSIM_SIGNATURE_BIT) {
        call->answer->signature[call->answer->signature_size - 1] ^= 1u;
    }
    return PASSKEYSIM_OK;
}

static passkeysim_code write_answer(passkeysim_call *call) {
    passkeysim_code code = call->new_key ? make_key(call) : PASSKEYSIM_OK;
    if (code != PASSKEYSIM_OK) {
        return code;
    }
    count_up(call);
    memcpy(call->answer->id, call->key.id, sizeof call->key.id);
    if (!passkeysim_client_write(call) || !passkeysim_device_write(call)) {
        return PASSKEYSIM_E_ARG;
    }
    return call->new_key ? PASSKEYSIM_OK : sign(call);
}

static passkeysim_key *key_for(passkeysim_device *device, const passkeysim_request *request) {
    uint8_t hash[PASSKEYSIM_HASH_BYTES];
    if (!sha256_of(request->address.ptr, request->address.len, hash)) {
        return NULL;
    }
    for (size_t at = device->key_count; at > 0; at--) {
        passkeysim_key *key = &device->keys[at - 1];
        if (memcmp(key->address_hash, hash, sizeof hash) == 0 &&
            (request->id == NULL || memcmp(key->id, request->id, sizeof key->id) == 0)) {
            return key;
        }
    }
    return NULL;
}

static passkeysim_code answer_with(passkeysim *sim, passkeysim_call *call, passkeysim_key *stored) {
    passkeysim_code code = PASSKEYSIM_SILENT;
    if (!fault_shows(call->device, call->request, call->new_key)) {
        return PASSKEYSIM_E_FAULT;
    }
    simrng_seed(&call->random, simrng_u64(&sim->random));
    if (call->request->fault != PASSKEYSIM_NO_ANSWER) {
        code = write_answer(call);
    }
    if (code == PASSKEYSIM_OK) {
        *stored = call->key;
    } else {
        memset(call->answer, 0, sizeof *call->answer);
    }
    if (code == PASSKEYSIM_OK || code == PASSKEYSIM_SILENT) {
        keep_challenge(call->device, call->request);
    }
    return code;
}

passkeysim_code passkeysim_make(passkeysim *sim, size_t device, const passkeysim_request *request,
                                passkeysim_answer *answer) {
    passkeysim_call call = {.request = request, .answer = answer, .new_key = true};
    passkeysim_code code;
    if (!arguments_ok(sim, device, request, answer)) {
        return PASSKEYSIM_E_ARG;
    }
    memset(answer, 0, sizeof *answer);
    call.device = &sim->devices[device];
    if (call.device->key_count == PASSKEYSIM_KEYS) {
        return PASSKEYSIM_E_FULL;
    }
    code = answer_with(sim, &call, &call.device->keys[call.device->key_count]);
    if (code == PASSKEYSIM_OK) {
        call.device->key_count++;
    }
    return code;
}

passkeysim_code passkeysim_touch(passkeysim *sim, size_t device, const passkeysim_request *request,
                                 passkeysim_answer *answer) {
    passkeysim_call call = {.request = request, .answer = answer};
    passkeysim_key *stored;
    if (!arguments_ok(sim, device, request, answer)) {
        return PASSKEYSIM_E_ARG;
    }
    memset(answer, 0, sizeof *answer);
    call.device = &sim->devices[device];
    stored = key_for(call.device, request);
    if (stored == NULL) {
        return PASSKEYSIM_E_NO_KEY;
    }
    call.key = *stored;
    return answer_with(sim, &call, stored);
}
