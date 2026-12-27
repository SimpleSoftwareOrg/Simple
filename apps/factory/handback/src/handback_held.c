#include "apps/factory/handback/src/handback_facts.h"
#include "lib/base/core/buf.h"

static const char *const held_by[PROJECT_HOLDERS + 1] = {"", " by a person", " by the release", " by the loop", " by a limit"};

static void put_words(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void put_reasons(core_buf_t *text, const project_row *row) {
    const char *before = " is held";
    if (row->facts.state != PROJECT_OPEN) put_words(text, " is closed in the list of projects");
    if (row->facts.state != PROJECT_OPEN) before = " and held";
    for (uint8_t holder = 1; holder <= PROJECT_HOLDERS; holder++) {
        if (project_hold_of(row, holder) == NULL) continue;
        put_words(text, before);
        put_words(text, held_by[holder]);
        before = " and";
    }
}

bool handback_held(const project_book *book, char *into, size_t bytes) {
    core_buf_t text;
    if (book == NULL || book->count > PROJECT_MOST || !core_buf_init(&text, into, bytes)) return false;
    for (uint32_t row = 0; row < book->count; row++) {
        if (project_may_start(&book->rows[row])) continue;
        put_words(&text, core_buf_str(&text).len == 0u ? "project " : "; project ");
        core_buf_put_u64(&text, book->rows[row].facts.project);
        core_buf_put_char(&text, ' ');
        core_buf_put_str(&text, project_texts_of(&book->rows[row]).name);
        put_reasons(&text, &book->rows[row]);
    }
    (void)core_buf_cstr(&text);
    return !core_buf_overflow(&text);
}
