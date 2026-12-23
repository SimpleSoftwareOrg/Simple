#ifndef LIB_DRV_ROOTSERVE_ROOTSERVE_H
#define LIB_DRV_ROOTSERVE_ROOTSERVE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evhost/evhost.h"

bool root_path_with(char *into, const char *dir, const char *suffix);
const signin_store *root_keys_of(void *context);
int32_t root_places_open(const root_crew *crew);
void root_hosting_prepare(const root_crew *crew, const evhost_config *template);
uint64_t root_push_mark(const evhost_config *hosting);
const root_driver_spec *root_default_drivers(uint8_t *count);
const root_driver_spec *root_active_drivers(const root_memory *memory, uint8_t *count);
bool root_drivers_sound(const root_driver_spec *drivers, uint8_t count);
int32_t root_drivers_init(const root_crew *crew);
bool root_loop_init(const root_crew *crew);
bool root_media_init(const root_crew *crew);
bool root_hooks_init(const root_crew *crew);
bool root_wire_hooks(root_wiring *wiring, const ev_system *system, const root_wish *wish);
void root_hooks_listen(const root_crew *crew);
bool root_exports_init(const root_crew *crew);
void root_media_listen(const root_crew *crew);
int32_t root_events_open(const root_crew *crew);
void root_kept_mend(const root_crew *crew);
int32_t root_settle(const root_crew *crew, uint16_t issuer_kind);
int32_t root_settings_check(const root_crew *crew);
int32_t root_settings_push(const root_crew *crew);
bool root_settings_retry(root_memory *memory);
bool root_settings_holding(const root_memory *memory);
uint32_t root_settings_stop_cause(const root_memory *memory);
void root_ready_begin(const root_crew *crew);
void root_ready_check(const root_crew *crew);
int32_t root_turn_one(const root_crew *crew);
int32_t root_serve_all(const root_crew *crew);
int32_t root_exit(const root_crew *crew, int32_t code);

#endif
