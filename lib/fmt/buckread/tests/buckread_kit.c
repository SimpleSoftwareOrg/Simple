#include "lib/fmt/buckread/tests/buckread_kit.h"

#include <stdint.h>

#include "lib/base/core/buf.h"

enum { KIT_TARGETS = BUCKREAD_TARGETS + 1, KIT_ARGUMENTS = 8300, KIT_ITEMS = 65536, KIT_NAMES = 64, KIT_SHOWN = 8192 };

static buckread_target kit_targets[KIT_TARGETS];
static buckread_argument kit_arguments[KIT_ARGUMENTS];
static buckread_item kit_items[KIT_ITEMS];
static buckread_named kit_names[KIT_NAMES];
static buckread_answer kit_answer;
static char kit_text[KIT_SHOWN];
static char kit_shown[KIT_SHOWN];

static const buckread_memory kit_memory = {
    .targets = kit_targets,
    .arguments = kit_arguments,
    .items = kit_items,
    .names = kit_names,
    .target_room = KIT_TARGETS,
    .argument_room = KIT_ARGUMENTS,
    .item_room = KIT_ITEMS,
    .name_room = KIT_NAMES,
};

static const char *const kit_kinds[] = {"c_library", "c_test", "c_fuzz", "c_embed", "c_binary"};
static const char *const kit_codes[] = {"read", "not ours", "twice", "no name", "bad label", "full", "too large"};

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_quoted(core_buf_t *into, core_str_t text) {
    put(into, "\"");
    core_buf_put_str(into, text);
    put(into, "\"");
}

static void put_label(core_buf_t *into, const buckread_item *item) {
    core_buf_put_str(into, item->cell);
    put(into, "//");
    core_buf_put_str(into, item->package);
    put(into, ":");
    core_buf_put_str(into, item->text);
}

static void put_plain(core_buf_t *into, const buckread_item *item) {
    if (item->sort == BUCKREAD_NUMBER) {
        core_buf_put_u64(into, item->number);
    } else if (item->sort == BUCKREAD_TRUTH) {
        put(into, item->number != 0u ? "True" : "False");
    } else {
        put_quoted(into, item->text);
    }
}

static void show_item(core_buf_t *into, const buckread_item *item) {
    if (item->sort == BUCKREAD_LABEL) {
        put_label(into, item);
        return;
    }
    put(into, item->sort == BUCKREAD_PATTERN ? "*" : "");
    put(into, item->sort == BUCKREAD_LEFT_OUT ? "-" : "");
    put_plain(into, item);
}

static void show_argument(core_buf_t *into, const buckread_argument *argument) {
    core_buf_put_str(into, argument->name);
    put(into, argument->list ? " = [" : " = ");
    for (uint32_t index = 0; index < argument->item_count; index++) {
        put(into, index > 0u ? " " : "");
        show_item(into, &kit_items[argument->first_item + index]);
    }
    put(into, argument->list ? "]" : "");
}

static void show_target(core_buf_t *into, const buckread_target *target) {
    core_buf_put_u64(into, target->line);
    put(into, " ");
    put(into, kit_kinds[target->kind]);
    put(into, " ");
    core_buf_put_str(into, target->name);
    for (uint32_t index = 0; index < target->argument_count; index++) {
        put(into, index > 0u ? "; " : ": ");
        show_argument(into, &kit_arguments[target->first_argument + index]);
    }
    put(into, "\n");
}

static const char *show_answer(void) {
    core_buf_t into;
    CORE_BUF_START(&into, kit_shown);
    if (kit_answer.code != BUCKREAD_READ) {
        put(&into, kit_codes[kit_answer.code]);
        put(&into, " ");
        core_buf_put_u64(&into, kit_answer.line);
        put(&into, " ");
        core_buf_put_str(&into, kit_answer.word);
    }
    for (uint32_t index = 0; index < kit_answer.targets; index++) {
        show_target(&into, &kit_targets[index]);
    }
    return core_buf_overflow(&into) ? "no room" : core_buf_cstr(&into);
}

const buckread_memory *buckread_kit_memory(void) {
    return &kit_memory;
}

static void read_text(core_str_t text, core_str_t package) {
    kit_answer = buckread_read(text, package, &kit_memory);
}

buckread_answer buckread_kit_read(core_str_t text, core_str_t package) {
    read_text(text, package);
    return kit_answer;
}

const char *buckread_kit_whole(const char *text, const char *package) {
    read_text(core_str_from_cstr(text), core_str_from_cstr(package));
    return show_answer();
}

const char *buckread_kit_show(const char *text) {
    core_buf_t into;
    CORE_BUF_START(&into, kit_text);
    put(&into, "load(\"@gate//rules:c.bzl\", \"c_library\", \"c_test\")\n");
    put(&into, text);
    return core_buf_overflow(&into) ? "no room" : buckread_kit_whole(core_buf_cstr(&into), "lib/a");
}

static uint32_t write_run(core_buf_t *into, const buckread_item *items, uint32_t count, buckread_sort sort) {
    uint32_t taken = 0;
    put(into, "[");
    while (taken < count && items[taken].sort == sort && items[taken].glob == items[0].glob) {
        put(into, taken > 0u ? ", \"" : "\"");
        if (sort == BUCKREAD_LABEL) {
            put_label(into, &items[taken]);
        } else {
            core_buf_put_str(into, items[taken].text);
        }
        put(into, "\"");
        taken++;
    }
    put(into, "]");
    return taken;
}

static uint32_t write_part(core_buf_t *into, const buckread_item *items, uint32_t count) {
    uint32_t taken;
    if (count == 0u || items[0].glob == 0u) {
        return write_run(into, items, count, count > 0u ? items[0].sort : BUCKREAD_TEXT);
    }
    put(into, "glob(");
    taken = write_run(into, items, count, BUCKREAD_PATTERN);
    if (taken < count && items[taken].sort == BUCKREAD_LEFT_OUT && items[taken].glob == items[0].glob) {
        put(into, ", exclude = ");
        taken += write_run(into, &items[taken], count - taken, BUCKREAD_LEFT_OUT);
    }
    put(into, ")");
    return taken;
}

static void write_argument(core_buf_t *into, const buckread_argument *argument) {
    const buckread_item *items = &kit_items[argument->first_item];
    uint32_t written = 0;
    core_buf_put_str(into, argument->name);
    put(into, " = ");
    if (!argument->list) {
        put_plain(into, items);
        return;
    }
    written = write_part(into, items, argument->item_count);
    while (written < argument->item_count) {
        put(into, " + ");
        written += write_part(into, &items[written], argument->item_count - written);
    }
}

bool buckread_kit_write(char *text, size_t room) {
    core_buf_t into;
    core_buf_start(&into, text, room);
    put(&into, "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n");
    for (uint32_t index = 0; index < kit_answer.targets && !core_buf_overflow(&into); index++) {
        put(&into, kit_kinds[kit_targets[index].kind]);
        for (uint32_t place = 0; place < kit_targets[index].argument_count; place++) {
            put(&into, place > 0u ? ", " : "(");
            write_argument(&into, &kit_arguments[kit_targets[index].first_argument + place]);
        }
        put(&into, ")\n");
    }
    return !core_buf_overflow(&into);
}
