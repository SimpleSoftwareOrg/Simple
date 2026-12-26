#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/ds/writeright/closed_txt.h"
#include "lib/ds/writeright/src/writeright_internal.h"
#include "lib/ds/writeright/writeright.h"

typedef struct kind_word {
    core_str_t word;
    writeright_kind kind;
} kind_word;

static const core_str_t blank = {" ", 1};
static const core_str_t line_end = {"\n", 1};
static const kind_word kind_words[] = {{{"build", 5}, WRITERIGHT_BUILD},
                                       {{"toolchain", 9}, WRITERIGHT_TOOLCHAIN},
                                       {{"headers", 7}, WRITERIGHT_HEADERS},
                                       {{"gate", 4}, WRITERIGHT_GATE},
                                       {{"events", 6}, WRITERIGHT_EVENTS}};

static bool row_of(core_str_t line, writeright_row *row) {
    core_str_t word;
    if (!core_str_split_once(line, blank, &row->folder, &word) || !writeright_good(row->folder, true)) return false;
    for (size_t index = 0; index < sizeof kind_words / sizeof kind_words[0]; index++) {
        if (!core_str_eq(kind_words[index].word, word)) continue;
        row->kind = kind_words[index].kind;
        return true;
    }
    return false;
}

static bool listed(const writeright_table *table, core_str_t folder) {
    for (uint32_t index = 0; index < table->count; index++) {
        if (core_str_eq(table->rows[index].folder, folder)) return true;
    }
    return false;
}

uint32_t writeright_read(core_str_t text, writeright_table *table) {
    uint32_t line = 0;
    memset(table, 0, sizeof *table);
    while (text.len != 0) {
        core_str_t words;
        writeright_row row;
        line++;
        if (!core_str_split_once(text, line_end, &words, &text) || !row_of(words, &row) || listed(table, row.folder) ||
            table->count == WRITERIGHT_ROWS) {
            table->count = 0;
            return line;
        }
        table->rows[table->count] = row;
        table->count++;
    }
    return table->count == 0 ? 1u : 0u;
}

uint32_t writeright_closed(writeright_table *table) {
    return writeright_read((core_str_t){(const char *)writeright_closed_txt, writeright_closed_txt_len}, table);
}
