#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"
#include "lib/fmt/eutime/eutime.h"

enum {
    TALLY_HOUR_S = 3600,
    TALLY_DAY_HOURS = 24,
    TALLY_DECIMAL = 10,
    TALLY_PHONE_BELOW = 600,
    TALLY_MICROS = 1000,
    TALLY_SLOW_STEP_MS = 20,
    TALLY_SLOW_PAUSE_MS = 60000,
    TALLY_SLOW_ANSWER_MS = 100,
    TALLY_SLOW_LINES = 20
};

static const char TALLY_OTHER[] = "other";
static const char TALLY_VIEWER[] = "viewer";

static bool pagetally_sign_sound(unsigned char code, bool dotted) {
    return (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9') || code == '_' || (dotted && code == '.');
}

static bool pagetally_name_sound(core_str_t name, bool dotted) {
    if (name.ptr == NULL || name.len == 0 || name.len > PAGESERVE_NAME_BYTES) return false;
    for (size_t index = 0; index < name.len; index++) {
        if (!pagetally_sign_sound((unsigned char)name.ptr[index], dotted)) return false;
    }
    return true;
}

static pageserve_name pagetally_name(core_str_t name, bool dotted) {
    pageserve_name kept = {.text = {0}, .len = sizeof TALLY_OTHER - 1u};
    if (!pagetally_name_sound(name, dotted)) {
        memcpy(kept.text, TALLY_OTHER, sizeof TALLY_OTHER - 1u);
        return kept;
    }
    memcpy(kept.text, name.ptr, name.len);
    kept.len = name.len;
    return kept;
}

static bool pagetally_same(const pageserve_name *left, const pageserve_name *right) {
    return left->len == right->len && memcmp(left->text, right->text, left->len) == 0;
}

static core_str_t pagetally_name_text(const pageserve_name *name) {
    return (core_str_t){.ptr = name->text, .len = name->len};
}

static pageserve_name pagetally_page_name(const pageserve *driver, uint32_t index) {
    const pageserve_asks *asks = &driver->config.asks;
    const pageserve_slot *slot = &driver->slots[index];
    if (pageserve_viewing(slot)) return pagetally_name(core_str_from_cstr(TALLY_VIEWER), false);
    if (slot->phase != PAGESERVE_WORKING || slot->person.standing != PAGESERVE_KNOWN) return pagetally_name(core_str_from_cstr(TALLY_OTHER), false);
    return pagetally_name(asks->ops->page_name(asks->context), false);
}

static void pagetally_open(pageserve *driver, core_buf_t *line) { CORE_BUF_START(line, driver->line); }
static void pagetally_text(core_buf_t *line, const char *text) { core_buf_put_str(line, core_str_from_cstr(text)); }
static void pagetally_say(const pageserve *driver, const core_buf_t *line) {
    if (!core_buf_overflow(line)) driver->config.sink.ops->say(driver->config.sink.context, false, core_buf_str(line));
}

static void pagetally_hour_name(const pageserve *driver, core_buf_t *line, const char *word) {
    uint64_t hour = driver->hour.number % TALLY_DAY_HOURS;
    pagetally_text(line, word);
    core_buf_put_char(line, ' ');
    if (hour < TALLY_DECIMAL) core_buf_put_char(line, '0');
    core_buf_put_u64(line, hour);
    pagetally_text(line, ":00: ");
}

static void pagetally_troubles_write(const pageserve_hour *hour, core_buf_t *line) {
    bool first = true;
    for (uint32_t index = 0; index < PAGESERVE_TROUBLES; index++) {
        if (hour->troubles[index] == 0) continue;
        pagetally_text(line, first ? ", trouble " : " ");
        core_buf_put_u64(line, index + 1u);
        core_buf_put_char(line, ':');
        core_buf_put_u64(line, hour->troubles[index]);
        first = false;
    }
}

static void pagetally_looks_write(pageserve *driver) {
    const pageserve_hour *hour = &driver->hour;
    core_buf_t line;
    pagetally_open(driver, &line);
    pagetally_hour_name(driver, &line, "looks");
    for (uint32_t index = 0; index < hour->page_count; index++) {
        if (index > 0) pagetally_text(&line, ", ");
        core_buf_put_str(&line, pagetally_name_text(&hour->pages[index].name));
        core_buf_put_char(&line, ' ');
        core_buf_put_u64(&line, hour->pages[index].looks);
    }
    if (hour->others > 0) {
        pagetally_text(&line, hour->page_count > 0 ? ", other " : "other ");
        core_buf_put_u64(&line, hour->others);
    }
    pagetally_troubles_write(hour, &line);
    pagetally_say(driver, &line);
}

static void pagetally_slow_part(core_buf_t *line, const char *word, const pageserve_name *name, uint64_t micros) {
    if (name->len == 0) return;
    pagetally_text(line, word);
    core_buf_put_str(line, pagetally_name_text(name));
    core_buf_put_char(line, ' ');
    core_buf_put_u64(line, micros);
    pagetally_text(line, " us, ");
}

static void pagetally_slow_write(pageserve *driver) {
    const pageserve_hour *hour = &driver->hour;
    core_buf_t line;
    pagetally_open(driver, &line);
    pagetally_hour_name(driver, &line, "slow");
    pagetally_slow_part(&line, "page ", &hour->slow_page, (uint64_t)hour->slow_page_ms * TALLY_MICROS);
    pagetally_slow_part(&line, "read ", &hour->slow_read, hour->slow_read_us);
    pagetally_text(&line, "failed ");
    core_buf_put_u64(&line, hour->failed);
    pagetally_text(&line, ", limited ");
    core_buf_put_u64(&line, hour->limited);
    pagetally_say(driver, &line);
}

static void pagetally_night_write(pageserve *driver) {
    const pageserve_night *night = &driver->night;
    char day[EUTIME_DAY_TEXT_BYTES];
    core_buf_t line;
    pagetally_open(driver, &line);
    pagetally_text(&line, "night ");
    core_buf_put_str(&line, (core_str_t){.ptr = day, .len = eutime_day_to_text(night->number, day, sizeof day)});
    pagetally_text(&line, ": people ");
    core_buf_put_u64(&line, night->people_count);
    pagetally_text(&line, ", phone ");
    core_buf_put_u64(&line, night->phone);
    pagetally_text(&line, ", wide ");
    core_buf_put_u64(&line, night->wide);
    pagetally_text(&line, ", presses ");
    core_buf_put_u64(&line, night->presses);
    pagetally_say(driver, &line);
}

static uint64_t pagetally_hour_of(const pageserve *driver, int64_t now_utc) {
    int64_t local = now_utc + eutime_offset_s(now_utc, driver->config.base_offset_s);
    return local < 0 ? 0 : (uint64_t)local / TALLY_HOUR_S;
}

void pageserve_tally_roll(pageserve *driver, int64_t now_utc) {
    uint64_t number = pagetally_hour_of(driver, now_utc);
    int32_t night = eutime_night(now_utc, driver->config.base_offset_s);
    if (number != driver->hour.number) {
        if (driver->hour.page_count > 0 || driver->hour.others > 0) {
            pagetally_looks_write(driver);
            pagetally_slow_write(driver);
        }
        memset(&driver->hour, 0, sizeof driver->hour);
        driver->hour.number = number;
    }
    if (night == driver->night.number) return;
    if (driver->night.phone > 0 || driver->night.wide > 0 || driver->night.presses > 0) pagetally_night_write(driver);
    memset(&driver->night, 0, sizeof driver->night);
    driver->night.number = night;
}

void pageserve_tally_press(pageserve *driver) {
    driver->night.presses++;
}

void pageserve_tally_press_strange(pageserve *driver) {
    static const char strange[] = "pageserve: a press got the answer of another one, and it was not sent";
    driver->config.sink.ops->say(driver->config.sink.context, true, core_str_from_cstr(strange));
}

void pageserve_tally_viewer(pageserve *driver) {
    core_buf_t line;
    driver->hour.viewed++;
    pagetally_open(driver, &line);
    pagetally_hour_name(driver, &line, TALLY_VIEWER);
    pagetally_text(&line, "look ");
    core_buf_put_u64(&line, driver->hour.viewed);
    pagetally_say(driver, &line);
}

void pageserve_tally_refused(pageserve *driver, uint16_t status) {
    driver->hour.others++;
    if (status == PAGESERVE_TOO_MANY) driver->hour.limited++;
}

void pageserve_tally_troubles(pageserve *driver, const pageserve_target *target) {
    for (uint32_t index = 0; index < target->trouble_count; index++) driver->hour.troubles[target->troubles[index] - 1u]++;
}

static void pagetally_page(pageserve_hour *hour, const pageserve_name *name) {
    pageserve_name other = pagetally_name(core_str_from_cstr(TALLY_OTHER), false);
    if (pagetally_same(name, &other)) {
        hour->others++;
        return;
    }
    for (uint32_t index = 0; index < hour->page_count; index++) {
        if (!pagetally_same(&hour->pages[index].name, name)) continue;
        hour->pages[index].looks++;
        return;
    }
    if (hour->page_count == PAGESERVE_NAMES) {
        hour->others++;
        return;
    }
    hour->pages[hour->page_count] = (pageserve_page_looks){.name = *name, .looks = 1};
    hour->page_count++;
}

static void pagetally_person(pageserve_night *night, uint32_t number) {
    for (uint32_t index = 0; index < night->people_count; index++) {
        if (night->people[index] == number) return;
    }
    if (night->people_count == PAGESERVE_NIGHT_PEOPLE) return;
    night->people[night->people_count] = number;
    night->people_count++;
}

static void pagetally_night(pageserve_night *night, const pageserve_slot *slot) {
    if (slot->person.standing != PAGESERVE_KNOWN) return;
    pagetally_person(night, slot->person.number);
    if (slot->target.wide < TALLY_PHONE_BELOW) night->phone++;
    else night->wide++;
}

static void pagetally_slowest(pageserve *driver, const pageserve_name *name, uint32_t work_ms) {
    const pageserve_asks *asks = &driver->config.asks;
    pageserve_hour *hour = &driver->hour;
    pageserve_read read;
    if (hour->slow_page.len == 0 || work_ms > hour->slow_page_ms) {
        hour->slow_page = *name;
        hour->slow_page_ms = work_ms;
    }
    if (asks->ops == NULL || asks->ops->slowest_read == NULL) return;
    read = asks->ops->slowest_read(asks->context);
    if (read.name.len == 0 || (hour->slow_read.len > 0 && read.micros <= hour->slow_read_us)) return;
    hour->slow_read = pagetally_name(read.name, true);
    hour->slow_read_us = read.micros;
}

void pageserve_tally_slow_minute(pageserve *driver) {
    core_buf_t line;
    if (driver->slow_lines == 0 || pageserve_now(driver) < pageserve_later(driver->slow_minute_ms, TALLY_SLOW_PAUSE_MS)) return;
    if (driver->slow_left_out > 0) {
        pagetally_open(driver, &line);
        pagetally_text(&line, "slow answers: ");
        core_buf_put_u64(&line, driver->slow_left_out);
        pagetally_text(&line, " more in a minute, left out here");
        pagetally_say(driver, &line);
    }
    driver->slow_lines = 0;
    driver->slow_left_out = 0;
}

static bool pagetally_slow_room(pageserve *driver) {
    pageserve_tally_slow_minute(driver);
    if (driver->slow_lines == TALLY_SLOW_LINES) {
        driver->slow_left_out++;
        return false;
    }
    if (driver->slow_lines == 0) driver->slow_minute_ms = pageserve_now(driver);
    driver->slow_lines++;
    return true;
}

static void pagetally_answer_slow(pageserve *driver, uint32_t index, const pageserve_name *name) {
    const pageserve_slot *slot = &driver->slots[index];
    const uint64_t whole = pageserve_now(driver) - slot->began_ms;
    core_buf_t line;
    if (whole <= TALLY_SLOW_ANSWER_MS || !pagetally_slow_room(driver)) return;
    pagetally_open(driver, &line);
    pagetally_text(&line, "slow answer: page ");
    core_buf_put_str(&line, pagetally_name_text(name));
    core_buf_put_char(&line, ' ');
    core_buf_put_u64(&line, whole);
    pagetally_text(&line, " ms, outside calls ");
    core_buf_put_u64(&line, slot->outside_ms);
    pagetally_text(&line, " ms, own work ");
    core_buf_put_u64(&line, slot->work_ms);
    pagetally_text(&line, " ms");
    pagetally_say(driver, &line);
}

static bool pagetally_counted(pageserve *driver, uint32_t index, pageserve_name *name) {
    const pageserve_slot *slot = &driver->slots[index];
    *name = pagetally_page_name(driver, index);
    plis_named(driver->config.listener, index, pagetally_name_text(name));
    if (slot->target.ahead) return false;
    pagetally_answer_slow(driver, index, name);
    return !pageserve_viewing(slot) && slot->target.was_len == 0;
}

void pageserve_tally_done(pageserve *driver, uint32_t index) {
    pageserve_name name;
    if (!pagetally_counted(driver, index, &name)) return;
    pagetally_page(&driver->hour, &name);
    pagetally_slowest(driver, &name, driver->slots[index].work_ms);
    pagetally_night(&driver->night, &driver->slots[index]);
}

void pageserve_tally_failed(pageserve *driver, uint32_t index) {
    pageserve_name name;
    if (pagetally_counted(driver, index, &name)) pagetally_page(&driver->hour, &name);
    if (!driver->slots[index].target.ahead) driver->hour.failed++;
}

void pageserve_tally_step(pageserve *driver, uint32_t index, uint64_t millis) {
    pageserve_slot *slot = &driver->slots[index];
    uint64_t now = pageserve_now(driver);
    pageserve_name name;
    core_buf_t line;
    uint32_t spent = millis > UINT32_MAX - slot->work_ms ? UINT32_MAX - slot->work_ms : millis & UINT32_MAX;
    slot->work_ms += spent;
    if (slot->target.ahead || millis <= TALLY_SLOW_STEP_MS) return;
    if (driver->slow_told_ms != 0 && now < pageserve_later(driver->slow_told_ms, TALLY_SLOW_PAUSE_MS)) return;
    driver->slow_told_ms = now;
    name = pagetally_page_name(driver, index);
    pagetally_open(driver, &line);
    pagetally_text(&line, "page ");
    core_buf_put_str(&line, pagetally_name_text(&name));
    pagetally_text(&line, ": a step took ");
    core_buf_put_u64(&line, millis);
    pagetally_text(&line, " ms");
    pagetally_say(driver, &line);
}
