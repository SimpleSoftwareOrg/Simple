#ifndef POSIX_TWIN_POSIX_TWIN_H
#define POSIX_TWIN_POSIX_TWIN_H

#include <stddef.h>
#include <stdint.h>

enum { PTWIN_VIEWS = 2, PTWIN_PAGE_BYTES = 4096 };

typedef enum ptwin_rc { PTWIN_OK = 0, PTWIN_E_ARG, PTWIN_E_SYSTEM, PTWIN_E_CLOSED } ptwin_rc;

typedef enum ptwin_kind { PTWIN_KIND_TRUE = 0, PTWIN_KIND_TRIAL, PTWIN_KIND_PLAIN } ptwin_kind;

typedef enum ptwin_state { PTWIN_CLOSED = 0, PTWIN_RESTS, PTWIN_TRIES, PTWIN_SPOILED, PTWIN_UNUSABLE } ptwin_state;

typedef struct ptwin_page {
    _Alignas(PTWIN_PAGE_BYTES) uint8_t bytes[PTWIN_PAGE_BYTES];
} ptwin_page;

typedef struct ptwin_area {
    ptwin_page *pages;
    size_t count;
} ptwin_area;

typedef struct ptwin_sys {
    int64_t (*page_bytes)(void *context);
    int64_t (*create)(void *context);
    int64_t (*resize)(void *context, int32_t file, size_t bytes);
    int64_t (*map)(void *context, ptwin_area place, int32_t file, ptwin_kind kind);
    int64_t (*drop)(void *context, ptwin_area place);
    void (*close)(void *context, int32_t file);
} ptwin_sys;

extern const ptwin_sys ptwin_sys_libc;

typedef struct ptwin {
    const ptwin_sys *sys;
    void *context;
    ptwin_page *pages;
    size_t view_pages;
    ptwin_state state;
} ptwin;

__attribute__((warn_unused_result)) ptwin_rc ptwin_open(ptwin *twin, const ptwin_sys *sys, void *context, ptwin_area area);
__attribute__((warn_unused_result)) ptwin_rc ptwin_open_real(ptwin *twin, ptwin_area area);
__attribute__((warn_unused_result)) ptwin_rc ptwin_open_copy(ptwin *twin, ptwin_area area);
__attribute__((warn_unused_result)) void *ptwin_true(const ptwin *twin);
__attribute__((warn_unused_result)) void *ptwin_begin(ptwin *twin);
__attribute__((warn_unused_result)) ptwin_rc ptwin_forget(ptwin *twin);
__attribute__((warn_unused_result)) ptwin_rc ptwin_close(ptwin *twin);

#endif
