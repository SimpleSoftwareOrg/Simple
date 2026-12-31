#ifndef LIB_DRV_ROOTSERVE_ROOTSERVE_H
#define LIB_DRV_ROOTSERVE_ROOTSERVE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evhost/evhost.h"

typedef struct root_ports {
    drv_open media;
    drv_open hooks;
    drv_open keys;
    drv_open pages;
    drv_open line;
    root_held held;
} root_ports;

__attribute__((warn_unused_result)) bool root_clear_begins(const root_crew *crew, ports_kfs_t *data);
__attribute__((warn_unused_result)) bool root_clear_ends(const root_crew *crew);
void root_wipe(void *bytes, size_t len);
void root_wipe_drivers(root_memory *memory);
__attribute__((warn_unused_result)) bool root_path_with(char *into, const char *dir, const char *suffix);
__attribute__((warn_unused_result)) const signin_store *root_keys_of(void *context);
__attribute__((warn_unused_result)) int32_t root_poisoned(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_places_open(const root_crew *crew);
void root_hosting_prepare(const root_crew *crew, const evhost_config *template);
__attribute__((warn_unused_result)) uint64_t root_push_mark(const evhost_config *hosting);
__attribute__((warn_unused_result)) const root_driver_spec *root_default_drivers(uint8_t *count);
__attribute__((warn_unused_result)) const root_driver_spec *root_active_drivers(const root_memory *memory, uint8_t *count);
__attribute__((warn_unused_result)) bool root_drivers_sound(const root_driver_spec *drivers, uint8_t count);
__attribute__((warn_unused_result)) int32_t root_drivers_init(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_loop_init(const root_crew *crew);
__attribute__((warn_unused_result)) core_str_t root_part_name(const root_memory *memory, uint8_t part);
__attribute__((warn_unused_result)) bool root_media_init(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_hooks_init(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_wire_hooks(root_wiring *wiring, const ev_system *system, const root_wish *wish);
void root_hooks_listen(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_line_take(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_line_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count);
__attribute__((warn_unused_result)) bool root_line_init(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_line_serves(const root_memory *memory);
void root_line_listen(const root_crew *crew);
void root_line_park(const root_memory *memory, root_line_parked *parked);
void root_line_restore(root_memory *memory, root_line_parked *parked);
void root_line_close_all(const root_crew *crew, root_line_parked *parked);
void root_line_end(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_line_calm(const void *self);
__attribute__((warn_unused_result)) bool root_line_rests(const void *self);
__attribute__((warn_unused_result)) bool root_exports_init(const root_crew *crew);
void root_media_listen(const root_crew *crew);
void root_media_note(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_events_open(const root_crew *crew);
void root_kept_mend(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_kept_whole(const root_crew *crew, const evplan *folded, blobs *stores);
__attribute__((warn_unused_result)) int32_t root_settle(const root_crew *crew, uint16_t issuer_kind);
__attribute__((warn_unused_result)) int32_t root_settings_check(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_settings_push(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_settings_retry(root_memory *memory);
__attribute__((warn_unused_result)) bool root_settings_holding(const root_memory *memory);
__attribute__((warn_unused_result)) uint32_t root_settings_stop_cause(const root_memory *memory);
void root_ready_begin(const root_crew *crew);
__attribute__((warn_unused_result)) root_ports root_ports_left(const root_memory *memory);
void root_ports_take(const root_crew *crew, const root_ports *left);
void root_ports_undo(const root_crew *crew, root_held held);
__attribute__((warn_unused_result)) uint32_t root_rows_missing(root_memory *memory);
void root_ready_check(const root_crew *crew);
void root_ready_say_late(const root_crew *crew, uint64_t after_ms);
__attribute__((warn_unused_result)) int32_t root_turn_one(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_listen_all(const root_crew *crew);
__attribute__((warn_unused_result)) bool root_calm(const root_memory *memory);
__attribute__((warn_unused_result)) bool root_rests(const root_memory *memory);
void root_forget(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_exit(const root_crew *crew, int32_t code);

#endif
