#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"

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
    compose_fuzz_require(posting_compose_utf16_units(text, &units) && units <= 300u);
    compose_fuzz_require(wanted->channel == 1u);
    compose_fuzz_require(wanted->brand >= 1u && wanted->brand <= 8u);
    compose_fuzz_require(wanted->event_start_utc > 0 && wanted->event_start_utc < 7258032000);
    compose_fuzz_require(wanted->revision == 1u && wanted->editor == 5u);
}

static void compose_fuzz_check(bool may_edit) {
    editorial_posting_audited audit;
    uint8_t is_error = 0;
    uint32_t drafts = posting_compose_bench_count(EDITORIAL_DRAFT_WANTED);
    compose_fuzz_require(drafts <= 1u && posting_compose_bench_total() == drafts + 2u);
    compose_fuzz_require(posting_compose_bench_reply(compose_fuzz_words, &is_error));
    compose_fuzz_require(posting_compose_bench_audit(&audit));
    compose_fuzz_require(audit.action == 2u);
    compose_fuzz_require((audit.outcome == 1u) == (drafts == 1u));
    compose_fuzz_require((is_error == 0u) == (drafts == 1u));
    compose_fuzz_require(may_edit || drafts == 0u);
    if (drafts == 1u) compose_fuzz_accepted();
}

static void compose_fuzz_again(const posting_compose_bench_call *call) {
    if (posting_compose_bench_count(EDITORIAL_DRAFT_WANTED) == 0u) return;
    compose_fuzz_require(posting_compose_bench_keep());
    compose_fuzz_require(posting_compose_bench_submit(call) == EVTEST_OK);
    compose_fuzz_require(posting_compose_bench_count(EDITORIAL_DRAFT_WANTED) == 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint32_t persons[4] = {5u, 5u, 6u, 0u};
    posting_compose_bench_call call = {.tool = 22u, .caller = CALL_CALLER_PERSON};
    if (size < COMPOSE_FUZZ_LEAD) return 0;
    call.person = persons[data[0] % 4u];
    if (data[1] % 8u == 7u) call.caller = CALL_CALLER_LOGGED;
    call.args.ptr = compose_fuzz_args;
    call.args.len = (data[2] & 1u) != 0u ? compose_fuzz_wrap(data + COMPOSE_FUZZ_LEAD, size - COMPOSE_FUZZ_LEAD)
                                         : compose_fuzz_raw(data + COMPOSE_FUZZ_LEAD, size - COMPOSE_FUZZ_LEAD);
    compose_fuzz_require(posting_compose_bench_open());
    posting_compose_bench_channel(1u, 300u, 1u);
    compose_fuzz_require(posting_compose_bench_submit(&call) == EVTEST_OK);
    compose_fuzz_check(call.person == 5u && call.caller == CALL_CALLER_PERSON);
    compose_fuzz_again(&call);
    return 0;
}
