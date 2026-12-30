#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"
#include "lib/view/screendoc/tests/screendoc_compute_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { FUZZ_BYTES = 8192, FUZZ_TOKENS_MAX = 200, FUZZ_JSON = 1 };

static const char *const fuzz_written[] = {
    "${", "}", "(", ")", ", ", ": ", "'", " ", "a: ", "b: ", "value: ", "values: ", "field: 'cents'", "where: 'state'", "is: 'paid'", "otherwise: 'none'",
    "if: ", "then: ", "else: ", "juiAdd(", "juiSubtract(", "juiMultiply(", "juiDivide(", "juiShare(", "juiSum(", "juiCount(", "juiChoose(", "juiKnown(",
    "juiEqual(", "juiLess(", "formatNumber(", "formatDate(", "required(", "not(", "till_cents", "guest_count", "night_day", "state", "late", "lines", "to",
    "title", "/page/today", "/page/now", "/bill/rows", "0", "100", "-1.5", "true", "\\\\"};

static const char *const fuzz_json[] = {
    "{\"@call\":\"juiSum\",\"args\":{\"values\":", "{\"@call\":\"juiCount\",\"args\":{\"values\":", "{\"@call\":\"formatNumber\",\"args\":{\"value\":",
    "{\"@call\":\"juiPick\",\"args\":{\"value\":", "{\"@call\":\"and\",\"args\":{\"values\":", "{\"@call\":\"juiKnown\",\"args\":{\"value\":",
    "{\"@path\":\"lines\"}", "{\"@path\":\"state\"}", "{\"@path\":\"till_cents\"}", "{\"@path\":\"/bill/rows\"}", "{\"@path\":\"late\"}", "[", "]", "}}", ",",
    ",\"field\":\"cents\"", ",\"from\":{\"open\":\"Open\",\"paid\":\"Paid\"}", ",\"otherwise\":\"none\"",
    ",\"where\":\"known\"", "\"text\"", "7", "true", "{}", "null"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char bytes[FUZZ_BYTES];
    core_buf_t text;
    if (size == 0 || !core_buf_init(&text, bytes, sizeof bytes)) return 0;
    bool json = data[0] % 2 == FUZZ_JSON;
    size_t count = json ? sizeof fuzz_json / sizeof *fuzz_json : sizeof fuzz_written / sizeof *fuzz_written;
    for (size_t index = 1; index < size && index <= FUZZ_TOKENS_MAX; index++) {
        core_buf_put_str(&text, core_str_from_cstr(json ? fuzz_json[data[index] % count] : fuzz_written[data[index] % count]));
    }
    if (core_buf_overflow(&text)) return 0;
    const char *said = json ? screendoc_kit_compute_text(core_buf_cstr(&text)) : screendoc_kit_compute_inline(core_buf_cstr(&text));
    if (screendoc_kit_broke(said)) abort();
    return 0;
}
