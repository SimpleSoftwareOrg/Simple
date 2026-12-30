#include "tools/landtrial/tests/landtrial_kit.h"

#include <string.h>

landtrial_room landtrial_kit_room;
char landtrial_kit_text[LANDTRIAL_TEXT];

landtrial_case landtrial_kit_calm(void) {
    return (landtrial_case){.name = "calm", .changes = 20, .changes_an_hour = 1, .checks = 32, .check_most_s = 20, .build_fixed_s = 60, .ends_hours = 100};
}

landtrial_request landtrial_kit_request(const landtrial_case *cases, uint32_t case_count) {
    return (landtrial_request){.cases = cases, .case_count = case_count, .seeds = 2, .first_seed = 1, .blame = landblame_next};
}

bool landtrial_kit_write(const landtrial_request *request) {
    core_buf_t text;
    return core_buf_init(&text, landtrial_kit_text, sizeof landtrial_kit_text) && landtrial_write(&landtrial_kit_room, request, &text);
}

const char *landtrial_kit_last_line(void) {
    const char *line = landtrial_kit_text;
    for (const char *end = strchr(line, '\n'); end != NULL && end[1] != '\0'; end = strchr(line, '\n')) line = end + 1;
    return line;
}
