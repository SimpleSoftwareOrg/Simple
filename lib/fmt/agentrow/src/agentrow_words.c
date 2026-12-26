#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/fmt/agentrow/agentrow.h"

static const char agentrow_sentence_before[] = "Your task is in the file ";
static const char agentrow_sentence_after[] =
    ". Read all of it with your file tool first, then do exactly what it says.";

static bool agentrow_is_plain(char byte) {
    static const char plain[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._/:-";
    return memchr(plain, byte, sizeof plain - 1u) != NULL;
}

static bool agentrow_value_valid(core_str_t value) {
    if (value.ptr == NULL || value.len == 0u || value.len > AGENTROW_VALUE_MAX || value.ptr[0] == '-') {
        return false;
    }
    for (size_t place = 0; place < value.len; place++) {
        if (!agentrow_is_plain(value.ptr[place])) {
            return false;
        }
    }
    return true;
}

static bool agentrow_job_valid(const agentrow_job *job) {
    return agentrow_value_valid(job->brief) && agentrow_value_valid(job->model) &&
           agentrow_value_valid(job->settings) &&
           (job->go_on ? agentrow_value_valid(job->session) : job->session.len == 0u);
}

static bool agentrow_slot_is(core_str_t slot, const char *name) {
    return core_str_eq(slot, core_str_from_cstr(name));
}

static bool agentrow_put_slot(core_buf_t *into, const agentrow_job *job, core_str_t slot) {
    if (agentrow_slot_is(slot, "prompt")) {
        core_buf_put_str(into, core_str_from_cstr(agentrow_sentence_before));
        core_buf_put_str(into, job->brief);
        core_buf_put_str(into, core_str_from_cstr(agentrow_sentence_after));
    } else if (agentrow_slot_is(slot, "model")) {
        core_buf_put_str(into, job->model);
    } else if (agentrow_slot_is(slot, "settings")) {
        core_buf_put_str(into, job->settings);
    } else if (agentrow_slot_is(slot, "session") && job->go_on) {
        core_buf_put_str(into, job->session);
    } else {
        return false;
    }
    return true;
}

static bool agentrow_put_word(core_buf_t *into, const agentrow_job *job, core_str_t rest) {
    core_str_t text;
    core_str_t slot;
    while (core_str_split_once(rest, core_str_from_cstr("{"), &text, &rest)) {
        core_buf_put_str(into, text);
        if (!core_str_split_once(rest, core_str_from_cstr("}"), &slot, &rest) || !agentrow_put_slot(into, job, slot)) {
            return false;
        }
    }
    core_buf_put_str(into, text);
    core_buf_put_char(into, '\0');
    return true;
}

static bool agentrow_put_list(core_buf_t *into, const agentrow_job *job, const char *const *list) {
    core_buf_t before = *into;
    bool known = !core_buf_overflow(into);
    for (size_t place = 0; known && list[place] != NULL; place++) {
        known = agentrow_put_word(into, job, core_str_from_cstr(list[place]));
    }
    if (known && !core_buf_overflow(into)) {
        return true;
    }
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}

bool agentrow_words(core_buf_t *into, const agentrow *row, const agentrow_job *job) {
    return into != NULL && row != NULL && job != NULL && agentrow_job_valid(job) &&
           agentrow_put_list(into, job, job->go_on ? row->go_on : row->start);
}

bool agentrow_environment(core_buf_t *into, const agentrow *row, const agentrow_job *job) {
    return into != NULL && row != NULL && job != NULL && agentrow_job_valid(job) &&
           agentrow_put_list(into, job, row->environment);
}
