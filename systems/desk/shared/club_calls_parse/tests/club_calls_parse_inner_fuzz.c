#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"

static _Alignas(8) unsigned char ccp_test_inner_fuzz_room[32768];
static _Alignas(8) unsigned char ccp_test_inner_fuzz_scratch[8192];
static char ccp_test_inner_fuzz_envelope[30000];
static club_calls_outer_out ccp_test_inner_fuzz_outer;
static club_calls_done_arg ccp_test_inner_fuzz_done;
static club_calls_job ccp_test_inner_fuzz_job;

static size_t ccp_test_inner_fuzz_escape(char *out, size_t len, unsigned char byte) {
    static const char hex[] = "0123456789abcdef";
    if (byte == '"' || byte == '\\') {
        out[len] = '\\';
        out[len + 1u] = (char)byte;
        return len + 2u;
    }
    if (byte < 0x20u || byte >= 0x7fu) {
        out[len] = '\\';
        out[len + 1u] = 'u';
        out[len + 2u] = '0';
        out[len + 3u] = '0';
        out[len + 4u] = hex[byte >> 4];
        out[len + 5u] = hex[byte & 15u];
        return len + 6u;
    }
    out[len] = (char)byte;
    return len + 1u;
}

static size_t ccp_test_inner_fuzz_build(const uint8_t *data, size_t size, char *out, size_t cap) {
    static const char prefix[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";
    static const char suffix[] = "\"}]}}";
    size_t len = sizeof prefix - 1u;
    size_t suffix_len = sizeof suffix - 1u;
    if (len + suffix_len >= cap) return 0u;
    memcpy(out, prefix, len);
    for (size_t index = 0u; index < size; index++) {
        if (len + 6u + suffix_len >= cap) return 0u;
        len = ccp_test_inner_fuzz_escape(out, len, data[index]);
    }
    memcpy(out + len, suffix, suffix_len);
    return len + suffix_len;
}

static void ccp_test_inner_fuzz_check_bounds(const club_calls_job *job) {
    if (job->lease_seq == 0u || job->lease_seq > (uint64_t)INT64_MAX) abort();
    if (job->lease_end_utc <= 0) abort();
    if (job->site_id == 0u) abort();
    if (job->flags > 3u) abort();
    if (job->text_bytes > 8192u) abort();
    if (job->image_count > 4u) abort();
}

static void ccp_test_inner_fuzz_check_images(const club_calls_job *job) {
    for (uint8_t index = 0u; index < job->image_count; index++) {
        if (job->images[index].byte_len == 0u || job->images[index].byte_len > 16777216u) abort();
    }
}

static void ccp_test_inner_fuzz_check(const club_calls_job *job, const club_calls_done_arg *done) {
    if (done->verdict > 9u || done->bad_detail > 8u) abort();
    if (done->verdict != 2u) return;
    ccp_test_inner_fuzz_check_bounds(job);
    ccp_test_inner_fuzz_check_images(job);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t input_len = size > 4096u ? 4096u : size;
    size_t envelope_len = ccp_test_inner_fuzz_build(data, input_len, ccp_test_inner_fuzz_envelope,
                                                    sizeof ccp_test_inner_fuzz_envelope);
    core_str_t body;
    club_calls_inner_in input;
    if (envelope_len == 0u) abort();
    body = (core_str_t){ccp_test_inner_fuzz_envelope, envelope_len};
    if (!club_calls_json_parse_outer(body, ccp_test_inner_fuzz_room, sizeof ccp_test_inner_fuzz_room,
                                     &ccp_test_inner_fuzz_outer)) abort();
    input = (club_calls_inner_in){.text = ccp_test_inner_fuzz_outer.text, .scratch = ccp_test_inner_fuzz_scratch,
                                  .scratch_cap = sizeof ccp_test_inner_fuzz_scratch, .operation = 1u};
    if (club_calls_json_parse_inner(&input, &ccp_test_inner_fuzz_done, &ccp_test_inner_fuzz_job)) {
        ccp_test_inner_fuzz_check(&ccp_test_inner_fuzz_job, &ccp_test_inner_fuzz_done);
    }
    return 0;
}
