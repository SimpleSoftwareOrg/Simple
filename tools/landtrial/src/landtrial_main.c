#include <stdio.h>

#include "lib/base/core/parse.h"
#include "tools/landtrial/landtrial.h"

static landtrial_room main_room;
static char main_text[LANDTRIAL_TEXT];

int main(int count, char **words) {
    landtrial_request request = {.cases = landtrial_cases, .case_count = LANDTRIAL_CASES, .seeds = LANDTRIAL_SEEDS, .blame = landblame_next};
    core_buf_t text;
    if (count == 2 && core_parse_u64(core_str_from_cstr(words[1]), &request.first_seed) && core_buf_init(&text, main_text, sizeof main_text) &&
        landtrial_write(&main_room, &request, &text)) {
        return fputs(main_text, stdout) != EOF && fflush(stdout) == 0 ? 0 : 1;
    }
    (void)fputs("usage: landtrial SEED\nWith a good SEED: a run ended too early, or the table is too long.\n", stderr);
    return 1;
}
