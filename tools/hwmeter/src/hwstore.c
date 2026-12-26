#include "tools/hwmeter/hwstore.h"

#include "lib/base/core/parse.h"

enum { HWSTORE_ARGUMENTS = 5, HWSTORE_WORD_BYTES = 8, HWSTORE_DAYS_MOST = 3650 };

static const char *const hwstore_words[HWNAME_KINDS] = {[HWNAME_SECONDS] = "seconds=", [HWNAME_MINUTES] = "minutes="};

static bool hwstore_line(void *ctx, hwline *line) {
    hwkeep_add(ctx, line);
    return true;
}

static hwname_kind hwstore_kind(core_str_t word) {
    hwname_kind kind = HWNAME_SECONDS;
    while (kind < HWNAME_KINDS && !core_str_starts_with(word, core_str_from_cstr(hwstore_words[kind]))) {
        kind++;
    }
    return kind;
}

static bool hwstore_number(core_str_t word, int64_t *days) {
    core_str_t text = {word.ptr + HWSTORE_WORD_BYTES, word.len - HWSTORE_WORD_BYTES};
    uint64_t number = 0;
    if (!core_parse_u64(text, &number) || number == 0u || number > HWSTORE_DAYS_MOST) {
        return false;
    }
    *days = (int64_t)number;
    return true;
}

static int hwstore_days(int count, char **arguments, hwkeep_days *days) {
    bool told[HWNAME_KINDS] = {false};
    while (count > HWSTORE_ARGUMENTS) {
        core_str_t word = core_str_from_cstr(arguments[count - 1]);
        hwname_kind kind = hwstore_kind(word);
        if (kind == HWNAME_KINDS) {
            return count;
        }
        if (told[kind] || !hwstore_number(word, &days->day[kind])) {
            return 0;
        }
        told[kind] = true;
        count--;
    }
    return count;
}

int hwstore_main(int count, char **arguments, hwloop *loop, hwstore *store) {
    const hwloop_sink sink = {hwstore_line, &store->keep};
    hwkeep_days days = hwkeep_usual;
    ports_kfs_t folder;
    int words = hwstore_days(count, arguments, &days);
    int code = words == 0 && count > 0 ? hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: DAYS is a number from 1 to 3650, and each word stands once\n")
                                       : hwprint_start(words, arguments, loop);
    if (code != HWPRINT_DONE) {
        return code;
    }
    if (!store->open_folder(store->ctx, arguments[3], &folder)) {
        return hwprint_end(loop, HWPRINT_REFUSED, "hwmeter: OUT is a folder that exists\n");
    }
    hwkeep_open(&store->keep, folder, &days);
    code = hwloop_run(loop, 0, &sink) ? HWPRINT_DONE : hwprint_end(loop, HWPRINT_BROKEN, "hwmeter: a clock failed\n");
    return hwkeep_flush(&store->keep) ? code : hwprint_end(loop, HWPRINT_BROKEN, "hwmeter: the last lines could not be written\n");
}
