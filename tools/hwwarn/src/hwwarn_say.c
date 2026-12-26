#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "tools/hwwarn/src/hwwarn_parts.h"

enum { STEP_MS = 600000, WEAR_FRESH_S = 172800 };

static const uint64_t bytes_a_gigabyte = 1000000000;
static const uint64_t bytes_a_megabyte = 1000000;

typedef struct say_words {
    const char *kind;
    const char *title;
    const char *front;
    const char *back;
    uint64_t number;
    uint64_t since_ms;
    uint64_t until_ms;
    bool has_number;
    bool daily;
} say_words;

static core_buf_t begin(char *storage, size_t bytes) {
    core_buf_t into;
    (void)core_buf_init(&into, storage, bytes);
    return into;
}

static core_str_t name_of(hwwarn *warn, const char *part) {
    core_buf_t into = begin(warn->name_text, sizeof warn->name_text);
    core_buf_put(&into, warn->machine, warn->machine_len);
    core_buf_put_str(&into, core_str_from_cstr(part));
    return core_buf_str(&into);
}

static core_str_t subject_of(hwwarn *warn, core_str_t name, bool daily) {
    core_buf_t into = begin(warn->subject_text, sizeof warn->subject_text);
    char day[EUTIME_DAY_TEXT_BYTES];
    uint64_t number = warn->now_ms / HWWARN_DAY_MS;
    core_buf_put_str(&into, name);
    if (daily && number <= INT32_MAX && eutime_day_to_text((int32_t)number, day, sizeof day) == sizeof day) {
        core_buf_put_char(&into, ' ');
        core_buf_put(&into, day, sizeof day);
    }
    return core_buf_str(&into);
}

static core_str_t words_of(hwwarn *warn, const say_words *said) {
    core_buf_t into = begin(warn->words_text, sizeof warn->words_text);
    core_buf_put_str(&into, core_str_from_cstr(said->front));
    if (said->has_number) core_buf_put_u64(&into, said->number);
    core_buf_put_str(&into, core_str_from_cstr(said->back));
    return core_buf_str(&into);
}

static void put_alarm(hwwarn *warn, core_str_t name, const say_words *said) {
    core_buf_t title = begin(warn->title_text, sizeof warn->title_text);
    alarmline alarm = {.kind = core_str_from_cstr(said->kind), .subject = subject_of(warn, name, said->daily)};
    core_buf_put_str(&title, name);
    core_buf_put_str(&title, core_str_from_cstr(said->title));
    alarm.title = core_buf_str(&title);
    alarm.words = words_of(warn, said);
    alarm.since_ms = said->since_ms - said->since_ms % HWWARN_HOUR_MS;
    alarm.until_ms = said->until_ms - said->until_ms % STEP_MS;
    if (alarmline_write(&warn->lines, &alarm)) warn->counts.alarms++;
}

static void set_floor_words(say_words *low, uint64_t floor) {
    low->has_number = true;
    if (floor >= bytes_a_gigabyte) {
        low->number = floor / bytes_a_gigabyte;
        low->back = " GB.";
    } else if (floor >= bytes_a_megabyte) {
        low->number = floor / bytes_a_megabyte;
        low->back = " MB.";
    } else {
        low->number = floor;
        low->back = " bytes.";
    }
}

static void say_fills(hwwarn *warn, core_str_t name, uint64_t since_ms, uint64_t until_ms) {
    say_words fills = {.kind = "disk-fills", .title = " is filling up", .since_ms = since_ms, .until_ms = until_ms,
                       .front = "At the pace of now no space is left at the time given.", .back = ""};
    if (until_ms == 0) {
        fills.title = " was about to be full";
        fills.front = "At the pace of now no time can be given, but the warning is not over yet.";
    }
    put_alarm(warn, name, &fills);
}

static void say_disk(hwwarn *warn, const hwwarn_disk *disk, const char *part) {
    say_words low = {.kind = "disk-low", .title = " is almost full", .since_ms = disk->since_ms,
                     .front = "Less space is free than its floor of "};
    set_floor_words(&low, disk->floor);
    if (disk->answer.full_s <= UINT64_MAX / HWWARN_SECOND_MS) low.until_ms = disk->answer.full_s * HWWARN_SECOND_MS;
    if (disk->answer.verdict == FILLRULE_FILLS) say_fills(warn, name_of(warn, part), low.since_ms, low.until_ms);
    if (disk->answer.verdict == FILLRULE_LOW) put_alarm(warn, name_of(warn, part), &low);
}

static void say_heat(hwwarn *warn, uint32_t place, const char *part) {
    const hwwarn_heat *heat = &warn->heats[place];
    say_words hot = {.kind = place == 0 ? "processor-hot" : "disk-hot", .title = " is too hot", .since_ms = heat->since_ms,
                     .front = "It is above ", .number = warn->rules.heat[place].limit,
                     .back = " degrees for five minutes or longer.", .has_number = true};
    if (heat->verdict == HARMRULE_HOT) put_alarm(warn, name_of(warn, part), &hot);
}

static void say_unknown(hwwarn *warn, core_str_t name) {
    say_words unknown = {.kind = "wear-unknown", .title = ": wear is not known", .since_ms = warn->now_ms - warn->now_ms % HWWARN_DAY_MS,
                         .front = "No used life is known from the last two days. Not known is not the same as fine.", .back = "", .daily = true};
    put_alarm(warn, name, &unknown);
}

static void say_wear(hwwarn *warn, const hwwarn_wear *wear) {
    say_words failing = {.kind = "disk-failing", .title = " is failing", .since_ms = wear->since_ms, .back = ""};
    say_words wears_out = {.kind = "disk-wears-out", .title = " wears out", .since_ms = wear->since_ms, .back = ""};
    bool fresh = warn->now_ms / HWWARN_SECOND_MS - wear->known_s <= WEAR_FRESH_S;
    failing.front = wear->answer.cause == HARMRULE_SPARE ? "Its spare blocks are used up." : "Its errors grew twice within seven days.";
    wears_out.front = "90% or more of its rated life is used.";
    if (wear->answer.verdict == HARMRULE_FAILING) put_alarm(warn, wear->label, &failing);
    else if (wear->answer.verdict == HARMRULE_WEARS_OUT) put_alarm(warn, wear->label, &wears_out);
    else if (!fresh || wear->answer.verdict == HARMRULE_UNKNOWN) say_unknown(warn, wear->label);
}

void hwwarn_say(hwwarn *warn) {
    static const char *const disk_names[HWWARN_DISKS] = {" disk 0", " disk 1"};
    static const char *const heat_names[HWWARN_HEATS] = {" processor", " disk 0", " disk 1"};
    for (uint32_t place = 0; place < HWWARN_DISKS; place++) say_disk(warn, &warn->disks[place], disk_names[place]);
    for (uint32_t place = 0; place < HWWARN_HEATS; place++) say_heat(warn, place, heat_names[place]);
    for (uint32_t place = 0; place < warn->wear_count; place++) say_wear(warn, &warn->wears[place]);
    if (warn->wear_count == 0) say_unknown(warn, name_of(warn, " disks"));
}
