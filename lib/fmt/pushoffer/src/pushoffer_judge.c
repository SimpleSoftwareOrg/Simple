#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/pushoffer/pushoffer.h"

static const char *const refusal_reasons[PUSHOFFER_REFUSALS] = {
    "",
    "the push did not arrive whole",
    "one push offers one change",
    "nothing can be deleted by a push",
    "offer a change under refs/for/latest/, no other name can be pushed",
    "the word must be item-N, pr-N or push-N",
    "at most 16 options",
    "an option has at most 256 bytes",
    "only the options item= and class= are known",
    "an option stands twice",
    "item= must be the number of the piece of work",
    "class= must be none, repair-latest or repair-production",
};

typedef struct option_flags {
    bool item_seen;
    bool class_seen;
} option_flags;

static bool all_zeros(const char *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (bytes[index] != '0') {
            return false;
        }
    }
    return true;
}

static bool parse_positive(core_str_t text, uint64_t *value) {
    unsigned char first;
    if (text.len == 0) {
        return false;
    }
    first = (unsigned char)text.ptr[0];
    if (first < '1' || first > '9') {
        return false;
    }
    return core_parse_u64(text, value);
}

static bool match_prefix(core_str_t text, const char *prefix, core_str_t *rest) {
    core_str_t start = core_str_from_cstr(prefix);
    if (!core_str_starts_with(text, start)) {
        return false;
    }
    *rest = (core_str_t){text.ptr + start.len, text.len - start.len};
    return true;
}

static bool read_word(core_str_t name, pushoffer_offer *found) {
    core_str_t tail;
    if (match_prefix(name, "item-", &tail)) {
        found->word = PUSHOFFER_ITEM;
    } else if (match_prefix(name, "pr-", &tail)) {
        found->word = PUSHOFFER_PULL;
    } else if (match_prefix(name, "push-", &tail)) {
        found->word = PUSHOFFER_PUSH;
    } else {
        return false;
    }
    if (!parse_positive(tail, &found->number)) {
        return false;
    }
    if (found->word == PUSHOFFER_ITEM) {
        found->item = found->number;
    }
    return true;
}

static pushoffer_refusal read_item_option(core_str_t value, option_flags *seen, pushoffer_offer *found) {
    uint64_t number = 0;
    if (seen->item_seen) {
        return PUSHOFFER_OPTION_TWICE;
    }
    seen->item_seen = true;
    if (!parse_positive(value, &number)) {
        return PUSHOFFER_BAD_ITEM;
    }
    if (found->word == PUSHOFFER_ITEM && number != found->number) {
        return PUSHOFFER_BAD_ITEM;
    }
    found->item = number;
    return PUSHOFFER_FINE;
}

static pushoffer_refusal read_class_option(core_str_t value, option_flags *seen, pushoffer_offer *found) {
    if (seen->class_seen) {
        return PUSHOFFER_OPTION_TWICE;
    }
    seen->class_seen = true;
    if (core_str_eq(value, core_str_from_cstr("none"))) {
        found->class = PUSHOFFER_CLASS_NONE;
    } else if (core_str_eq(value, core_str_from_cstr("repair-latest"))) {
        found->class = PUSHOFFER_CLASS_REPAIR_LATEST;
    } else if (core_str_eq(value, core_str_from_cstr("repair-production"))) {
        found->class = PUSHOFFER_CLASS_REPAIR_PRODUCTION;
    } else {
        return PUSHOFFER_BAD_CLASS;
    }
    return PUSHOFFER_FINE;
}

static pushoffer_refusal check_one_option(core_str_t opt, option_flags *seen, pushoffer_offer *found) {
    core_str_t value;
    if (match_prefix(opt, "item=", &value)) {
        return read_item_option(value, seen, found);
    }
    if (match_prefix(opt, "class=", &value)) {
        return read_class_option(value, seen, found);
    }
    return PUSHOFFER_UNKNOWN_OPTION;
}

static pushoffer_refusal check_options(const pushoffer_reader *reader, pushoffer_offer *found) {
    option_flags seen = {false, false};
    if (reader->option_count > PUSHOFFER_OPTIONS) {
        return PUSHOFFER_MANY_OPTIONS;
    }
    if (reader->option_too_long) {
        return PUSHOFFER_LONG_OPTION;
    }
    for (uint32_t index = 0; index < reader->option_count; index++) {
        core_str_t opt = {reader->options[index].bytes, reader->options[index].length};
        pushoffer_refusal refusal = check_one_option(opt, &seen, found);
        if (refusal != PUSHOFFER_FINE) {
            return refusal;
        }
    }
    return PUSHOFFER_FINE;
}

static pushoffer_refusal check_command(const pushoffer_command *command, pushoffer_offer *found) {
    core_str_t name = {command->name, command->name_length};
    core_str_t rest;
    if (all_zeros(command->new_id, PUSHOFFER_ID_BYTES)) {
        return PUSHOFFER_DELETES;
    }
    if (!match_prefix(name, "refs/for/latest/", &rest)) {
        return PUSHOFFER_OTHER_NAME;
    }
    if (!read_word(rest, found)) {
        return PUSHOFFER_BAD_WORD;
    }
    found->name = name;
    found->commit = (core_str_t){command->new_id, PUSHOFFER_ID_BYTES};
    return PUSHOFFER_FINE;
}

static pushoffer_refusal check_whole(const pushoffer_reader *reader, pushoffer_offer *found) {
    pushoffer_refusal refusal = check_command(&reader->commands[0], found);
    return refusal == PUSHOFFER_FINE ? check_options(reader, found) : refusal;
}

pushoffer_refusal pushoffer_judge(const pushoffer_reader *reader, pushoffer_offer *offer) {
    pushoffer_offer found = {0};
    pushoffer_refusal refusal;
    if (offer != NULL) {
        memset(offer, 0, sizeof *offer);
    }
    if (reader == NULL || offer == NULL || reader->state != PUSHOFFER_WHOLE) {
        return PUSHOFFER_NOT_WHOLE;
    }
    if (reader->command_count != 1) {
        return PUSHOFFER_MANY_COMMANDS;
    }
    refusal = check_whole(reader, &found);
    if (refusal == PUSHOFFER_FINE) {
        *offer = found;
    }
    return refusal;
}

const char *pushoffer_reason(pushoffer_refusal refusal) {
    if ((int)refusal < 0 || refusal >= PUSHOFFER_REFUSALS) {
        return "";
    }
    return refusal_reasons[refusal];
}
