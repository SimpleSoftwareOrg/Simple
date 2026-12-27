#include <stdio.h>
#include <string.h>

#include "tools/landmove/tests/landmove_kit.h"

enum { WORDS_LEAST = 4, WORDS_ORDER = 7, SAMPLE_AGREEMENTS = 8 };

static landmove_kit kit;
static core_str_t parts[SAMPLE_AGREEMENTS * 3];

static bool number_of(core_str_t text, uint32_t *number) {
    char digits[16] = {0};
    if (text.len == 0 || text.len >= sizeof digits) return false;
    memcpy(digits, text.ptr, text.len);
    return sscanf(digits, "%u", number) == 1;
}

static bool take_row(const char *word, uint32_t index) {
    core_str_t *part = &parts[(size_t)index * 3];
    core_str_t version;
    core_str_t rest;
    landorder_agreement *row = &kit.order.content.move.agreement[index];
    *row = (landorder_agreement){.kind = LANDORDER_KIND_READER, .class = LANDORDER_CLASS_NONE};
    bool good = core_str_split_once(core_str_from_cstr(word), core_str_from_cstr(":"), &part[0], &rest)
             && core_str_split_once(rest, core_str_from_cstr(":"), &row->commit, &part[1])
             && core_str_split_once(part[0], core_str_from_cstr("."), &part[0], &version);
    if (core_str_starts_with(part[1], core_str_from_cstr("owner"))) {
        part[1] = core_str_from_cstr("3");
        row->kind = LANDORDER_KIND_PROTECTED_FILE;
        row->settled = 1;
    }
    kit.order.content.move.agreements = index + 1;
    return good && number_of(part[0], &row->agreement.change) && number_of(version, &row->agreement.version) && number_of(part[1], &row->who);
}

static void ask(char **words) {
    static char trees[2][64];
    landmove_kit_begin(&kit);
    (void)snprintf(trees[0], sizeof trees[0], "git:%s", words[3]);
    (void)snprintf(trees[1], sizeof trees[1], "git:%s", words[2]);
    kit.question.tree = core_str_from_cstr(trees[0]);
    kit.question.tree_ahead = core_str_from_cstr(trees[1]);
    landmove_kit_ask(&kit);
}

static int print_order(int count, char **words) {
    core_buf_t into;
    landmove_kit_seal(&kit);
    kit.order.content.move.repository = core_str_from_cstr(words[4]);
    kit.order.content.move.old = core_str_from_cstr(words[5]);
    kit.order.content.move.new = core_str_from_cstr(words[6]);
    kit.order.content.move.agreements = 0;
    for (int index = WORDS_ORDER; index < count && index < WORDS_ORDER + SAMPLE_AGREEMENTS; index++) {
        if (!take_row(words[index], kit.order.content.move.agreements)) return 1;
    }
    (void)core_buf_init(&into, kit.text, sizeof kit.text);
    if (landorder_write(&into, &kit.order) != LANDORDER_FINE) return 1;
    return fputs(kit.text, stdout) < 0 ? 1 : 0;
}

int main(int count, char **words) {
    char hex[LANDMOVE_DIGEST_HEX + 1];
    if (count < WORDS_LEAST) return 1;
    ask(words);
    if (strcmp(words[1], "order") == 0 && count >= WORDS_ORDER) return print_order(count, words);
    for (size_t index = 0; index < LANDQUESTION_DIGEST_BYTES; index++) (void)snprintf(hex + index * 2, 3, "%02x", kit.question.digest.bytes[index]);
    return puts(hex) < 0 ? 1 : 0;
}
