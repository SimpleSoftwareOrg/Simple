#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "tools/landtrial/landtrial.h"

enum { HEAD = 14 };

static landtrial_room g_room;
static char g_text[LANDTRIAL_TEXT];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static landtrial_case case_of(const uint8_t *data) {
    return (landtrial_case){.name = "any", .changes = data[1] % 24u, .changes_an_hour = 1u + data[2] % 60u, .checks = 1u + data[3] % 32u,
                            .check_most_s = data[4], .build_fixed_s = data[5], .breaks_permille = data[6], .breaks_with_permille = data[7],
                            .main_breaks = data[8] % 2u, .sick_one_in = data[9] % 8u, .unsteady_reds = data[10] % 9u, .unsteady_runs = 9,
                            .ends_hours = data[11] % 16u, .is_only_shown = data[12] % 2u != 0};
}

static void check_sum(const landtrial_sum *sum, uint32_t seeds) {
    require(sum->all[LANDTRIAL_LANDED] + sum->all[LANDTRIAL_SENT_BACK] + sum->all[LANDTRIAL_LEFT_OVER] <= sum->all[LANDTRIAL_CHANGES]);
    require(sum->all[LANDTRIAL_WRONG_BLAME] <= sum->all[LANDTRIAL_SENT_BACK]);
    require(sum->all[LANDTRIAL_WRONG_BLAME_WORST] <= sum->all[LANDTRIAL_WRONG_BLAME]);
    require(sum->all[LANDTRIAL_WRONG_BLAME] <= seeds * sum->all[LANDTRIAL_WRONG_BLAME_WORST]);
    require(sum->all[LANDTRIAL_MEDIAN_S] <= sum->all[LANDTRIAL_90TH_S] && sum->all[LANDTRIAL_90TH_S] <= sum->all[LANDTRIAL_LONGEST_S]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    landtrial_case tried;
    landtrial_request request = {.cases = &tried, .case_count = 1, .blame = landblame_next};
    core_buf_t text;
    if (size < HEAD) return 0;
    tried = case_of(data);
    request.first_seed = data[0];
    request.seeds = 1u + data[13] % 2u;
    require(core_buf_init(&text, g_text, sizeof g_text));
    require(landtrial_write(&g_room, &request, &text));
    for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) check_sum(&g_room.rules[rule], request.seeds);
    require((strstr(g_text, "\n\nreached\n") != NULL) == (tried.is_only_shown || g_room.failures[0] == 0));
    require((strstr(g_text, "\n\nnot reached: any: ") != NULL) == (!tried.is_only_shown && g_room.failures[0] != 0));
    return 0;
}
