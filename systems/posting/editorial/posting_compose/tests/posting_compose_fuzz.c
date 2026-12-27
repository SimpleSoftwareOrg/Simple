#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"
#include "systems/posting/editorial/posting_length/posting_length.h"

enum { COMPOSE_FUZZ_LEAD = 4, COMPOSE_FUZZ_ARGS = 16384 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char compose_fuzz_args[COMPOSE_FUZZ_ARGS];
static char compose_fuzz_words[POSTING_COMPOSE_BENCH_REPLY_BYTES];
static posting_compose_bench_draft compose_fuzz_draft;

static void compose_fuzz_require(bool holds) {
    if (!holds) abort();
}

static size_t compose_fuzz_wrap(const uint8_t *data, size_t size) {
    static const char lead[] = "{\"key\":\"fuzz\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":9,\"text\":\"";
    size_t body = size < 8300u ? size : 8300u;
    size_t used = sizeof lead - 1u;
    memcpy(compose_fuzz_args, lead, used);
    if (body > 0) memcpy(compose_fuzz_args + used, data, body);
    memcpy(compose_fuzz_args + used + body, "\"}", 2);
    return used + body + 2u;
}

static size_t compose_fuzz_pictured(const uint8_t *data, size_t size) {
    static const char lead[] = "{\"key\":\"fuzz\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":9,"
                               "\"text\":\"x\",\"image_url\":\"https://media.example.test/poster/";
    size_t body = size < 300u ? size : 300u;
    size_t used = sizeof lead - 1u;
    memcpy(compose_fuzz_args, lead, used);
    if (body > 0) memcpy(compose_fuzz_args + used, data, body);
    memcpy(compose_fuzz_args + used + body, "\"}", 2);
    return used + body + 2u;
}

static void compose_fuzz_picture(void) {
    static editorial_post_images_set change;
    static posting_pictures_image row;
    core_str_t base = core_str_from_cstr("https://media.example.test/poster");
    compose_fuzz_require(posting_compose_bench_picture(&change, &row));
    compose_fuzz_require(change.count == 1u && row.url_len <= sizeof row.url);
    compose_fuzz_require(posting_pictures_under_base(base, (core_str_t){.ptr = row.url, .len = row.url_len}));
}

static size_t compose_fuzz_raw(const uint8_t *data, size_t size) {
    size_t body = size < sizeof compose_fuzz_args ? size : sizeof compose_fuzz_args;
    if (body > 0) memcpy(compose_fuzz_args, data, body);
    return body;
}

static void compose_fuzz_accepted(void) {
    const editorial_draft_wanted *wanted = &compose_fuzz_draft.wanted;
    core_str_t text;
    uint64_t units = 0;
    compose_fuzz_require(posting_compose_bench_wanted(&compose_fuzz_draft));
    text = compose_fuzz_draft.text;
    compose_fuzz_require(text.len == wanted->text_bytes);
    compose_fuzz_require(text.len >= 1u && text.len <= 8192u);
    compose_fuzz_require(posting_length_units(CHANNELS_SERVICE_BOT, text, &units) && units <= 300u);
    compose_fuzz_require(wanted->channel == 1u);
    compose_fuzz_require(wanted->brand >= 1u && wanted->brand <= 8u);
    compose_fuzz_require(wanted->event_start_utc > 0 && wanted->event_start_utc < 7258032000);
    compose_fuzz_require(wanted->revision == 1u && wanted->editor == 5u);
}

static void compose_fuzz_check(bool may_edit) {
    editorial_posting_audited audit;
    uint8_t is_error = 0;
    uint32_t drafts = posting_compose_bench_count(EDITORIAL_DRAFT_WANTED);
    uint32_t pictures = posting_compose_bench_count(EDITORIAL_POST_IMAGES_SET);
    compose_fuzz_require(drafts <= 1u && pictures <= 1u && posting_compose_bench_total() == drafts + pictures + 2u);
    if (pictures == 1u) compose_fuzz_picture();
    compose_fuzz_require(posting_compose_bench_reply(compose_fuzz_words, &is_error));
    compose_fuzz_require(posting_compose_bench_audit(&audit));
    compose_fuzz_require(audit.action == 2u);
    compose_fuzz_require((audit.outcome == 1u) == (is_error == 0u));
    compose_fuzz_require(may_edit || (drafts == 0u && is_error != 0u));
    compose_fuzz_require(drafts == 1u || is_error != 0u || strstr(compose_fuzz_words, "\nnext: nothing is stored. ") != NULL);
    compose_fuzz_require(drafts == 0u || strstr(compose_fuzz_words, "nothing is stored") == NULL);
    if (drafts == 1u) compose_fuzz_accepted();
}

static void compose_fuzz_replace(const uint8_t *data, size_t size) {
    static const char digits[] = "0123456789abcdef";
    static char args[512];
    posting_compose_bench_call call = {.tool = 22u, .caller = CALL_CALLER_PERSON, .person = 5u, .args = {.ptr = args}};
    const posts_entry *entry = &posting_compose_bench_posts()->entries[0];
    size_t used = sizeof "{\"post_id\":\"" - 1u;
    size_t body = size < 300u ? size : 300u;
    static const char middle[] = "\",\"image_url\":\"https://media.example.test/poster/";
    memcpy(args, "{\"post_id\":\"", used);
    for (size_t index = 0; index < 2u * EDITORIAL_ID_BYTES; index++) {
        args[used++] = digits[(entry->post_id[index / 2u] >> (index % 2u == 0 ? 4 : 0)) & 0x0F];
    }
    memcpy(args + used, middle, sizeof middle - 1u);
    used += sizeof middle - 1u;
    if (body > 0) memcpy(args + used, data, body);
    memcpy(args + used + body, "\"}", 2);
    call.args.len = used + body + 2u;
    compose_fuzz_require(posting_compose_bench_submit(&call) == EVTEST_OK);
    compose_fuzz_require(posting_compose_bench_count(EDITORIAL_DRAFT_WANTED) == 0u);
    compose_fuzz_require(posting_compose_bench_count(EDITORIAL_POST_IMAGES_SET) <= 1u);
}

static void compose_fuzz_again(const posting_compose_bench_call *call) {
    if (posting_compose_bench_count(EDITORIAL_DRAFT_WANTED) == 0u) return;
    compose_fuzz_require(posting_compose_bench_keep());
    compose_fuzz_require(posting_compose_bench_submit(call) == EVTEST_OK);
    compose_fuzz_require(posting_compose_bench_count(EDITORIAL_DRAFT_WANTED) == 0u);
}

static size_t compose_fuzz_week(const uint8_t *data, size_t size) {
    static const char lead[] = "{\"week\":\"1970-01-05\",\"channel\":1,\"lang\":\"en\"";
    size_t body = size < 300u ? size : 300u;
    size_t used = sizeof lead - 1u;
    memcpy(compose_fuzz_args, lead, used);
    if (body > 0) memcpy(compose_fuzz_args + used, data, body);
    if (body == 0 || data[0] % 2u == 0u) {
        memcpy(compose_fuzz_args + used + body, "}", 1);
        return used + body + 1u;
    }
    return used + body;
}

static size_t compose_fuzz_args_of(uint8_t shape, const uint8_t *data, size_t size) {
    uint8_t pick = shape % 4u;
    if (pick == 0u) return compose_fuzz_raw(data, size);
    if (pick == 1u) return compose_fuzz_wrap(data, size);
    return pick == 2u ? compose_fuzz_pictured(data, size) : compose_fuzz_week(data, size);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint32_t persons[4] = {5u, 5u, 6u, 0u};
    posting_compose_bench_call call = {.tool = 22u, .caller = CALL_CALLER_PERSON};
    if (size < COMPOSE_FUZZ_LEAD) return 0;
    call.person = persons[data[0] % 4u];
    if (data[1] % 8u == 7u) call.caller = CALL_CALLER_LOGGED;
    call.args.ptr = compose_fuzz_args;
    call.args.len = compose_fuzz_args_of(data[2], data + COMPOSE_FUZZ_LEAD, size - COMPOSE_FUZZ_LEAD);
    compose_fuzz_require(posting_compose_bench_open());
    posting_compose_bench_base("https://media.example.test/poster");
    posting_compose_bench_channel(1u, 300u, 1u);
    compose_fuzz_require(posting_compose_bench_submit(&call) == EVTEST_OK);
    compose_fuzz_check(call.person == 5u && call.caller == CALL_CALLER_PERSON);
    compose_fuzz_again(&call);
    if (posting_compose_bench_posts()->count == 1u) compose_fuzz_replace(data + COMPOSE_FUZZ_LEAD, size - COMPOSE_FUZZ_LEAD);
    return 0;
}
