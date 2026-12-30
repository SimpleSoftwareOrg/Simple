#include "lib/fmt/checkreport/tests/checkreportkit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_FILE = 0x31, KIT_OTHER_FILE = 0x51 };

static checkreport kit_seen;

void checkreportkit_hash(uint8_t hash[CHECKREPORT_HASH_BYTES], uint32_t first) {
    for (uint32_t place = 0; place < CHECKREPORT_HASH_BYTES; place++) hash[place] = testfit_low_u8(first + place);
}

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static void add_lists(checkreport *report) {
    report->find_count = 1;
    report->find[0] = (checkreport_find){text_of("door/entry.c:12"), text_of("r2"), text_of("an unknown ticket gets in"), 0};
    report->example_count = 3;
    report->example[0] = (checkreport_example){1, CHECKREPORT_EXAMPLE_PASSED, 0};
    report->example[1] = (checkreport_example){2, CHECKREPORT_EXAMPLE_FAILED, 0};
    report->example[2] = (checkreport_example){7, CHECKREPORT_EXAMPLE_NOT_RUN, 0};
    report->rule_count = 2;
    report->rule[0] = (checkreport_rule){.text = text_of("r1_a_ticket_goes_in_once"), .number = 1, .checked = true};
    report->rule[1] = (checkreport_rule){.text = text_of("the list comes later"), .number = 2};
    report->file_count = 2;
    report->file[0] = (checkreport_file){.path = text_of("list/phone-dark.png"), .bytes = 48211};
    checkreportkit_hash(report->file[0].hash, KIT_FILE);
    report->file[1] = (checkreport_file){.path = text_of("list/phone-light.png")};
    checkreportkit_hash(report->file[1].hash, KIT_OTHER_FILE);
}

void checkreportkit_sample(checkreport *report) {
    memset(report, 0, sizeof *report);
    report->check = text_of("examples");
    report->tool = text_of("designtests 4 of today");
    checkreportkit_hash(report->input, CHECKREPORTKIT_INPUT);
    report->expected = 4;
    report->covered = 4;
    report->finds = 1;
    add_lists(report);
}

core_str_t checkreportkit_write(checkreportkit_text *text, const checkreport *report) {
    bool written = core_buf_init(&text->into, text->bytes, sizeof text->bytes) && checkreport_write(report, &text->into) == CHECKREPORT_FINE;
    return written ? core_buf_str(&text->into) : (core_str_t){NULL, 0};
}

static core_str_t close_text(checkreportkit_text *text) {
    static const char signs[] = "0123456789abcdef";
    uint8_t hash[SHA256_BYTES] = {0};
    if (!sha256_of(text->bytes, core_buf_len(&text->into), hash)) abort();
    core_buf_put_str(&text->into, text_of("end "));
    for (uint32_t place = 0; place < SHA256_BYTES; place++) {
        core_buf_put_char(&text->into, signs[hash[place] / 16u]);
        core_buf_put_char(&text->into, signs[hash[place] % 16u]);
    }
    core_buf_put_char(&text->into, '\n');
    return core_buf_str(&text->into);
}

core_str_t checkreportkit_seal(checkreportkit_text *text, core_str_t body) {
    CORE_BUF_START(&text->into, text->bytes);
    core_buf_put_str(&text->into, body);
    return close_text(text);
}

core_str_t checkreportkit_body(core_str_t written) {
    return (core_str_t){written.ptr, written.len < CHECKREPORTKIT_END_BYTES ? 0 : written.len - CHECKREPORTKIT_END_BYTES};
}

core_str_t checkreportkit_with(checkreportkit_text *text, core_str_t written, const char *old, const char *fresh) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(checkreportkit_body(written), text_of(old), &head, &tail)) return (core_str_t){NULL, 0};
    CORE_BUF_START(&text->into, text->bytes);
    core_buf_put_str(&text->into, head);
    core_buf_put_str(&text->into, text_of(fresh));
    core_buf_put_str(&text->into, tail);
    return close_text(text);
}

checkreport_judgement checkreportkit_judge(const checkreport *report) {
    uint8_t input[CHECKREPORT_HASH_BYTES];
    checkreportkit_hash(input, CHECKREPORTKIT_INPUT);
    return checkreport_judge(report, text_of("examples"), input);
}

bool checkreportkit_refused(core_str_t text, checkreport_reason reason, uint32_t line) {
    static const checkreport zeros;
    checkreport_refusal refusal = {CHECKREPORT_FINE, 0};
    memset(&kit_seen, 1, sizeof kit_seen);
    if (checkreport_read(text, &kit_seen, &refusal) || memcmp(&kit_seen, &zeros, sizeof zeros) != 0) return false;
    return refusal.reason == reason && refusal.line == line && checkreportkit_judge(&kit_seen).answer == CHECKREPORT_DID_NOT_SAY;
}
