#include "lib/drv/figurefile/figurefile.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/drv/figurefile/src/figurefile_parts.h"

static const int64_t figurefile_most_seconds = INT64_MAX / CORE_MILLIS_PER_SECOND;

int64_t figurefile_ms(int64_t seconds, int64_t milliseconds) {
    if (seconds >= figurefile_most_seconds) return INT64_MAX;
    if (seconds <= -figurefile_most_seconds) return INT64_MIN;
    return seconds * CORE_MILLIS_PER_SECOND + milliseconds;
}

static bool figurefile_ports_fit(const figurefile_config *config) {
    if (config->sys == NULL || config->sys->see == NULL || config->sys->read == NULL || config->take == NULL || config->take->take == NULL) return false;
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    return config->wall.ops != NULL && config->wall.ops->now_utc != NULL;
}

static bool figurefile_text_fits(core_str_t text, size_t most) {
    return text.len > 0 && text.len <= most && text.ptr != NULL && memchr(text.ptr, 0, text.len) == NULL;
}

static bool figurefile_place_fits(const figurefile_config *config, uint32_t file) {
    const figurefile_place *place = &config->places[file];
    if (!figurefile_text_fits(place->name, FIGUREFILE_NAME_BYTES)) return false;
    if (!figurefile_text_fits(place->address, FIGUREFILE_ADDRESS_BYTES) || place->address.ptr[0] != '/') return false;
    for (uint32_t earlier = 0; earlier < file; earlier++) {
        if (core_str_eq(config->places[earlier].name, place->name)) return false;
    }
    return true;
}

static bool figurefile_config_fits(const figurefile_config *config) {
    if (config == NULL || !figurefile_ports_fit(config)) return false;
    if (config->places == NULL || config->count == 0 || config->count > FIGUREFILE_FILES) return false;
    for (uint32_t file = 0; file < config->count; file++) {
        if (!figurefile_place_fits(config, file)) return false;
    }
    return true;
}

bool figurefile_init(figurefile *files, const figurefile_config *config) {
    if (files == NULL) return false;
    memset(files, 0, sizeof *files);
    if (!figurefile_config_fits(config)) return false;
    for (uint32_t file = 0; file < config->count; file++) {
        const figurefile_place *place = &config->places[file];
        memcpy(files->slot[file].name, place->name.ptr, place->name.len);
        memcpy(files->slot[file].address, place->address.ptr, place->address.len);
    }
    files->config = *config;
    files->config.places = NULL;
    return true;
}

static uint32_t figurefile_wait_ms(const figurefile *files) {
    uint64_t passed;
    if (files->config.count == 0) return FIGUREFILE_LOOK_MS;
    if (!files->looked) return 0;
    passed = files->config.mono.ops->now_ms(files->config.mono.ctx) - files->looked_ms;
    return passed >= FIGUREFILE_LOOK_MS ? 0 : (FIGUREFILE_LOOK_MS - passed) & UINT32_MAX;
}

void figurefile_turn(figurefile *files) {
    if (figurefile_wait_ms(files) != 0) return;
    files->looked_ms = files->config.mono.ops->now_ms(files->config.mono.ctx);
    files->looked = true;
    for (uint32_t file = 0; file < files->config.count; file++) figurefile_look(files, file);
}

static bool figurefile_now(const figurefile *files, int64_t *now_ms) {
    ports_wall_time_t now = {0};
    if (files->config.wall.ops->now_utc(files->config.wall.ctx, &now) != PORTS_WALL_OK) return false;
    *now_ms = figurefile_ms(now.sec, now.ms);
    return true;
}

figurefile_report figurefile_report_of(const figurefile *files, uint32_t file) {
    figurefile_report report = {0};
    const figurefile_slot *slot;
    int64_t now_ms = 0;
    if (file >= files->config.count) return report;
    slot = &files->slot[file];
    report.state = slot->state;
    report.fault = slot->fault;
    report.rows = slot->rows;
    report.has_rows = slot->has_rows;
    report.written_ms = slot->written_ms;
    report.age_known = slot->has_rows && figurefile_now(files, &now_ms);
    if (report.age_known && now_ms > slot->written_ms) report.age_ms = (uint64_t)now_ms - (uint64_t)slot->written_ms;
    return report;
}

static bool figurefile_driver_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t figurefile_driver_idle(const void *self) {
    return figurefile_wait_ms(self);
}

static void figurefile_driver_turn(void *self, const drv_turn *turn) {
    (void)turn;
    figurefile_turn(self);
}

static bool figurefile_driver_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops figurefile_ops = {.take = figurefile_driver_take, .idle_ms = figurefile_driver_idle,
                                       .turn = figurefile_driver_turn, .busy = figurefile_driver_busy};

drv figurefile_driver(figurefile *files) {
    return (drv){.self = files, .ops = &figurefile_ops};
}
