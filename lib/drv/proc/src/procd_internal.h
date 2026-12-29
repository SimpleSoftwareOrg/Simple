#ifndef LIB_DRV_PROC_SRC_PROCD_INTERNAL_H
#define LIB_DRV_PROC_SRC_PROCD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/proc/proc.h"

enum {
    PROCD_KIND_COUNT = 10,
    PROCD_UINT_DIGITS = 20,
    PROCD_DECIMAL = 10,
    PROCD_MICROS = 1000,
    PROCD_ROOT_MAX = 1024,
    PROCD_POLL_MAX_MS = 1000,
    PROCD_FLUSH_MAX_MS = 60000
};

typedef struct procd_request {
    proc_start_wanted fixed;
    uint64_t seq;
    const char *program;
    const char *cwd;
    const char *args;
} procd_request;

__attribute__((warn_unused_result)) bool procd_take(void *self, const evhost_delivery *delivery);
__attribute__((warn_unused_result)) uint32_t procd_idle_ms(const void *self);
void procd_turn(void *self, const drv_turn *turn);
__attribute__((warn_unused_result)) bool procd_busy(const void *self);
__attribute__((warn_unused_result)) uint32_t procd_report(const void *self, drv_watch *watches, uint32_t capacity);
__attribute__((warn_unused_result)) uint64_t procd_now(const procd *driver);
__attribute__((warn_unused_result)) procd_run *procd_run_find(procd *driver, uint64_t run_id);
__attribute__((warn_unused_result)) procd_run *procd_free_run(procd *driver);
__attribute__((warn_unused_result)) const procd_program *procd_program_find(const procd *driver, const char *name, size_t len);
__attribute__((warn_unused_result)) bool procd_rows_ok(const procd_config *config);
__attribute__((warn_unused_result)) bool procd_ident_ok(const char *text, size_t len);
__attribute__((warn_unused_result)) bool procd_uint_ok(const char *text, size_t len);
__attribute__((warn_unused_result)) bool procd_path_ok(const char *text, size_t len);
__attribute__((warn_unused_result)) bool procd_build(const procd *driver, procd_run *run, const procd_program *program, const procd_request *request);
__attribute__((warn_unused_result)) bool procd_prefix(const char *instance, char *out, size_t capacity);
void procd_flush(procd *driver);
void procd_sweep_begin(procd *driver);
void procd_sweep_turn(procd *driver, uint64_t now);
__attribute__((warn_unused_result)) bool procd_sweeping(const procd *driver);
__attribute__((warn_unused_result)) bool procd_swept(const procd *driver);
void procd_emit(procd *driver, uint16_t kind, const void *payload, uint16_t len);
void procd_refuse(procd *driver, uint64_t run_id, uint64_t request_seq, uint8_t reason);
void procd_started(procd *driver, const procd_run *run);
void procd_finish(procd *driver, const procd_run *run);
void procd_read(procd *driver, procd_run *run, pproc_stream_t stream, uint64_t now);
void procd_due(procd *driver, procd_run *run, uint64_t now);
__attribute__((warn_unused_result)) bool procd_store_all(procd *driver, procd_run *run);

#endif
