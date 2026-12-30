#include "apps/factory/loop/issue/loopconf.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"

static const char *const loopconf_texts[LOOPCONF_TEXTS] = {
    [LOOPCONF_FACTORY_CALL] = "factory_call", [LOOPCONF_FACTORY_DIR] = "factory_dir", [LOOPCONF_BLOBS] = "blobs",
    [LOOPCONF_GH] = "gh",                     [LOOPCONF_REPO] = "repo",               [LOOPCONF_LABEL] = "label",
    [LOOPCONF_REQUIRED] = "required",         [LOOPCONF_DISK] = "disk",               [LOOPCONF_WORK] = "work",
    [LOOPCONF_MIRROR] = "mirror",             [LOOPCONF_GUARD] = "guard",             [LOOPCONF_GUARD_LIST] = "guard_list",
};

static const char *const loopconf_numbers[LOOPCONF_NUMBERS] = {
    [LOOPCONF_SINCE] = "since",
    [LOOPCONF_MINUTES] = "minutes",
    [LOOPCONF_RUNS_AT_ONCE] = "runs_at_once",
    [LOOPCONF_STARTS_A_DAY] = "starts_a_day",
    [LOOPCONF_OPEN_AT_ONCE] = "open_at_once",
    [LOOPCONF_TRIES] = "tries",
    [LOOPCONF_RERUNS] = "reruns",
    [LOOPCONF_DISK_FLOOR] = "disk_floor_gb",
    [LOOPCONF_MEMORY_FLOOR] = "memory_floor_gb",
    [LOOPCONF_PAUSE] = "pause",
    [LOOPCONF_PULL_PAUSE] = "pull_pause",
};

static const json_value_t *loopconf_get(const json_value_t *root, const char *name) {
    return json_obj_get(root, core_str_from_cstr(name));
}

static bool loopconf_read_words(const json_value_t *list, loopconf_words *words) {
    if (json_type(list) != JSON_ARRAY || json_len(list) > LOOPCONF_WORDS) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        if (!json_get_str(json_at(list, index), &words->word[index]) || words->word[index].len == 0) return false;
        words->count++;
    }
    return true;
}

enum { LOOPCONF_QUIET_BEGIN = 0, LOOPCONF_QUIET_END, LOOPCONF_QUIET_TIMES };

static bool loopconf_read_quiet(const json_value_t *list, loopconf *conf) {
    if (list == NULL) return true;
    if (json_type(list) != JSON_ARRAY || json_len(list) > LOOPCONF_QUIET) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        const json_value_t *pair = json_at(list, index);
        if (json_len(pair) != LOOPCONF_QUIET_TIMES || !json_get_str(json_at(pair, LOOPCONF_QUIET_BEGIN), &conf->quiet[index].begin)) return false;
        if (!json_get_str(json_at(pair, LOOPCONF_QUIET_END), &conf->quiet[index].end)) return false;
        conf->quiet_count++;
    }
    return true;
}

static bool loopconf_read_fields(const json_value_t *root, loopconf *conf) {
    for (size_t index = 0; index < LOOPCONF_TEXTS; index++) {
        if (!json_get_str(loopconf_get(root, loopconf_texts[index]), &conf->text[index]) || conf->text[index].len == 0) return false;
    }
    for (size_t index = 0; index < LOOPCONF_NUMBERS; index++) {
        if (!json_get_i64(loopconf_get(root, loopconf_numbers[index]), &conf->number[index]) || conf->number[index] < 0) return false;
    }
    return true;
}

static bool loopconf_read_text(const json_value_t *root, const char *name, core_str_t *text) {
    const json_value_t *value = loopconf_get(root, name);
    return value == NULL || json_get_str(value, text);
}

static bool loopconf_read_number(const json_value_t *root, const char *name, int64_t missing, int64_t *number) {
    const json_value_t *value = loopconf_get(root, name);
    *number = missing;
    return value == NULL || (json_get_i64(value, number) && *number >= 0);
}

static bool loopconf_read_flag(const json_value_t *root, const char *name, bool *flag) {
    const json_value_t *value = loopconf_get(root, name);
    *flag = false;
    return value == NULL || json_get_bool(value, flag);
}

static bool loopconf_read_check(const json_value_t *root, loopconf *conf) {
    if (!loopconf_read_number(root, "check_minutes", LOOPCONF_CHECK_MINUTES, &conf->check_minutes) || conf->check_minutes == 0) return false;
    if (!loopconf_read_text(root, "check_image", &conf->check_image) || !loopconf_read_text(root, "check_tools", &conf->check_tools)) return false;
    if (!loopconf_read_text(root, "gate_mirror", &conf->gate_mirror)) return false;
    if (!loopconf_read_flag(root, "read_beside_check", &conf->read_beside_check)) return false;
    if (conf->check_image.len > 0 && conf->docker.len == 0) return false;
    return (conf->check_image.len > 0) == (conf->check_tools.len > 0) && (conf->check_image.len > 0) == (conf->gate_mirror.len > 0);
}

static bool loopconf_read_optional(const json_value_t *root, loopconf *conf) {
    if (!loopconf_read_number(root, "reading_minutes", LOOPCONF_READING_MINUTES, &conf->reading_minutes)) return false;
    if (!loopconf_read_number(root, "project", LOOPCONF_FIRST_PROJECT, &conf->project) || conf->project == 0) return false;
    if (!loopconf_read_number(root, "unread_at_once", conf->number[LOOPCONF_OPEN_AT_ONCE], &conf->unread_at_once)) return false;
    if (!loopconf_read_number(root, "old_run_hours", LOOPCONF_OLD_RUN_HOURS, &conf->old_run_hours)) return false;
    if (!loopconf_read_number(root, "old_run_disk_gb", LOOPCONF_OLD_RUN_DISK, &conf->old_run_disk_gb)) return false;
    return loopconf_read_text(root, "deploy", &conf->deploy) && loopconf_read_text(root, "runs", &conf->runs)
           && loopconf_read_text(root, "docker", &conf->docker) && loopconf_read_check(root, conf);
}

bool loopconf_read(core_arena_t *arena, core_str_t text, loopconf *conf) {
    const json_value_t *root = NULL;
    memset(conf, 0, sizeof *conf);
    if (json_parse(arena, text, NULL, (json_output_t){&root, NULL}) != JSON_OK || !loopconf_read_fields(root, conf)) return false;
    if (conf->number[LOOPCONF_STARTS_A_DAY] > LOOPCONF_STARTS_MOST) return false;
    if (!loopconf_read_optional(root, conf)) return false;
    return loopconf_read_words(loopconf_get(root, "authors"), &conf->authors)
           && loopconf_read_words(loopconf_get(root, "never_labels"), &conf->never_labels)
           && loopconf_read_words(loopconf_get(root, "judges"), &conf->judges) && loopconf_read_quiet(loopconf_get(root, "quiet"), conf);
}

bool loopconf_read_order(core_arena_t *arena, core_str_t text, loopconf_order *order) {
    const json_value_t *root = NULL;
    order->count = 0;
    if (json_parse(arena, text, NULL, (json_output_t){&root, NULL}) != JSON_OK || json_type(root) != JSON_ARRAY) return false;
    if (json_len(root) > LOOPCONF_ORDER) return false;
    for (size_t index = 0; index < json_len(root); index++) {
        loopconf_ticket *ticket = &order->ticket[index];
        const json_value_t *one = json_at(root, index);
        *ticket = (loopconf_ticket){0};
        if (!json_get_i64(loopconf_get(one, "issue"), &ticket->issue) || ticket->issue <= 0) return false;
        ticket->why = json_str_or(loopconf_get(one, "why"), ticket->why);
        order->count++;
    }
    return true;
}

bool loopconf_in_order(const loopconf_order *order, int64_t issue) {
    for (uint32_t index = 0; index < order->count; index++) {
        if (order->ticket[index].issue == issue) return true;
    }
    return false;
}

bool loopconf_has(const loopconf_words *words, core_str_t word) {
    for (uint32_t index = 0; index < words->count; index++) {
        if (core_str_eq(words->word[index], word)) return true;
    }
    return false;
}
