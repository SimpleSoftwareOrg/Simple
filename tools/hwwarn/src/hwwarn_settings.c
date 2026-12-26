#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "tools/hwwarn/src/hwwarn_parts.h"

enum { WORDS = 4, FLOOR_MOST_GB = 1000000, HEAT_LEAST = 1, HEAT_MOST = 150 };

static const uint64_t bytes_a_gigabyte = 1000000000;

static bool is_word(core_str_t word, const char *wanted) {
    return core_str_eq(word, core_str_from_cstr(wanted));
}

static bool number_of(core_str_t word, uint64_t most, uint64_t *number) {
    return core_parse_u64(word, number) && *number > 0 && *number <= most;
}

static bool take_floor(const core_str_t *words, bool mine, hwwarn_rules *rules) {
    uint64_t gigabytes = 0;
    bool second = is_word(words[2], "1");
    if (!second && !is_word(words[2], "0")) return false;
    if (!number_of(words[3], FLOOR_MOST_GB, &gigabytes)) return false;
    if (mine) rules->floor[second ? 1 : 0] = gigabytes * bytes_a_gigabyte;
    return true;
}

static bool take_heat(const core_str_t *words, bool mine, hwwarn_rules *rules) {
    uint64_t degrees = 0;
    bool disk = is_word(words[2], "disk");
    if (!disk && !is_word(words[2], "processor")) return false;
    if (!number_of(words[3], HEAT_MOST, &degrees)) return false;
    if (!mine) return true;
    rules->heat[disk ? 1 : 0].limit = degrees & UINT32_MAX;
    if (disk) rules->heat[2].limit = degrees & UINT32_MAX;
    return true;
}

static bool take_setting(core_str_t line, core_str_t machine, hwwarn_rules *rules) {
    core_str_t words[WORDS];
    if (line.len == 0 || line.ptr[0] == '#') return true;
    if (hwwarn_split(line, words, WORDS) != WORDS) return false;
    if (is_word(words[0], "floor")) return take_floor(words, core_str_eq(words[1], machine), rules);
    return is_word(words[0], "heat") && take_heat(words, core_str_eq(words[1], machine), rules);
}

uint32_t hwwarn_rules_read(core_str_t settings, core_str_t machine, hwwarn_rules *rules) {
    uint32_t number = 0;
    *rules = (hwwarn_rules){.heat = {harmrule_processor_usual(), harmrule_disk_usual(), harmrule_disk_usual()}};
    while (settings.len > 0) {
        core_str_t line = hwwarn_next_line(&settings);
        number++;
        if (line.ptr[line.len - 1] != '\n') return number;
        line.len--;
        if (!take_setting(line, machine, rules)) return number;
    }
    return 0;
}
