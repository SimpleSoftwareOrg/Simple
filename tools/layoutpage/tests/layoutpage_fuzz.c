#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/layoutpage/layoutpage.h"

enum { WORDS = 4, CHOICES = 16, WISHES_MAX = 16 };

static const char *const pieces[WORDS][CHOICES] = {
    {"move ", "move ", "add ", "add ", "close ", "share ", "undo", "standard",
     "open ", "tile ", "tiles ", "tabs ", "phone ", "side ", "side ", "move "},
    {"runs", "alarms", "machines", "cost", "plan", "ghost", "1", "", "runs", "alarms", "machines", "notes", "left", "right", "bottom", "left"},
    {" into ", " left ", " right ", " top ", " bottom ", " 300", "", " beside ", " side ", " side ", " fold", " unfold", " 2", " 0", " -", ""},
    {"runs", "alarms", "machines", "cost", ".", "plan 0", "notes 1", "", "left", "right", "bottom", "", "", "", "", ""},
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static layoutpage page;
static char answer_bytes[LAYOUTPAGE_ANSWER_MAX];
static char line_bytes[LAYOUTPAGE_LINE_MAX];

static layoutpage_rc send(core_str_t line) {
    core_buf_t answer;
    uint32_t before = page.history.revision;
    layoutpage_rc result;
    if (!core_buf_init(&answer, answer_bytes, sizeof answer_bytes)) abort();
    result = layoutpage_line(&page, line, &answer);
    if (result == LAYOUTPAGE_BROKEN) abort();
    if (page.history.revision != before + (result == LAYOUTPAGE_SHOWN ? 1u : 0u)) abort();
    if ((core_buf_str(&answer).len == 0) != (result == LAYOUTPAGE_NO_ACTION)) abort();
    if (!core_str_eq(core_str_from_cstr(page.room.text), layouthistory_text(&page.history))) abort();
    if (strstr(core_buf_cstr(&answer), "deleteSurface") != NULL) abort();
    return result;
}

static void send_wish(const uint8_t *data) {
    core_buf_t line;
    if (!core_buf_init(&line, line_bytes, sizeof line_bytes)) abort();
    core_buf_put_str(&line, core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\"layout.change\",\"surfaceId\":\"layoutpage\","
                                               "\"sourceComponentId\":\"Dock\",\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":{\"change\":\""));
    for (uint32_t word = 0; word < WORDS; word++) {
        core_buf_put_str(&line, core_str_from_cstr(pieces[word][data[word] % CHOICES]));
    }
    core_buf_put_str(&line, core_str_from_cstr("\",\"base\":"));
    core_buf_put_char(&line, (char)('0' + (int)(page.history.revision % 10)));
    core_buf_put_str(&line, core_str_from_cstr("}}}"));
    if (send(core_buf_str(&line)) == LAYOUTPAGE_NO_ACTION) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t answer;
    if (!core_buf_init(&answer, answer_bytes, sizeof answer_bytes) || layoutpage_begin(&page, &answer) != LAYOUTPAGE_SHOWN) abort();
    (void)send((core_str_t){.ptr = (const char *)data, .len = size});
    for (size_t start = 0; start + WORDS <= size && start < (size_t)WORDS * WISHES_MAX; start += WORDS) send_wish(data + start);
    return 0;
}
