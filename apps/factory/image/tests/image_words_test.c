#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/factory/image/image_factory_agent.h"
#include "ctest/ctest.h"
#include "lib/fmt/agentrow/agentrow.h"

enum { SCRIPT_ROOM = 65537, WORDS_ROOM = 512, CLAUDE_ROW = 0, ANTIGRAVITY_ROW = 1 };

static char script[SCRIPT_ROOM];
static char words[WORDS_ROOM];

static void join_script_lines(void) {
    static const char line_end[] = " \\\n    ";
    const char *from = (const char *)factory_image_factory_agent_bytes;
    size_t used = 0;
    for (size_t place = 0; place < factory_image_factory_agent_bytes_len; used++) {
        size_t rest = factory_image_factory_agent_bytes_len - place;
        bool folded = rest >= sizeof line_end && memcmp(from + place, line_end, sizeof line_end - 1u) == 0;
        script[used] = from[place];
        place += folded ? sizeof line_end - 1u : 1u;
    }
    script[used] = '\0';
}

static const char *in_script(const char *word, const char *settings) {
    if (strcmp(word, "{prompt}") == 0) return "\"$prompt\"";
    if (strcmp(word, "{model}") == 0) return "\"$model\"";
    return strcmp(word, "{settings}") == 0 ? settings : word;
}

static size_t put_word(size_t used, const char *word) {
    size_t size = strlen(word);
    if (size + 1u >= sizeof words - used) return used;
    memcpy(words + used, word, size);
    words[used + size] = ' ';
    words[used + size + 1u] = '\0';
    return used + size + 1u;
}

static bool script_starts(const agentrow *row, const char *settings) {
    size_t used = put_word(0, row->program);
    for (size_t index = 0; row->start[index] != NULL; index++) {
        used = put_word(used, in_script(row->start[index], settings));
    }
    join_script_lines();
    return strstr(script, words) != NULL;
}

static void t_claude_code_starts_with_the_words_of_its_row(ctest_t *test) {
    const agentrow *row = agentrow_at(CLAUDE_ROW);
    CHECK_EQ_STR(test, row->program, "claude");
    CHECK(test, script_starts(row, "/etc/factory/claude.json"));
}

static void t_antigravity_starts_with_the_words_of_its_row(ctest_t *test) {
    const agentrow *row = agentrow_at(ANTIGRAVITY_ROW);
    CHECK_EQ_STR(test, row->program, "agy");
    CHECK(test, script_starts(row, "/etc/factory/agy.json"));
}

CTEST_SUITE("factory_image_words", {"claude_code_starts_with_the_words_of_its_row", t_claude_code_starts_with_the_words_of_its_row},
            {"antigravity_starts_with_the_words_of_its_row", t_antigravity_starts_with_the_words_of_its_row})
