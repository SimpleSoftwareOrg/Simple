#include <stdbool.h>
#include <string.h>

#include "lib/io/posix_twin/posix_twin.h"

enum { PTWIN_NO_FILE = -1 };

static bool has_all_calls(const ptwin_sys *sys) {
    return sys->page_bytes != NULL && sys->create != NULL && sys->resize != NULL && sys->map != NULL && sys->drop != NULL &&
           sys->close != NULL;
}

static bool has_two_halves(ptwin_area area) {
    return area.pages != NULL && area.count != 0 && area.count % PTWIN_VIEWS == 0;
}

static ptwin_area true_of(const ptwin *twin) {
    return (ptwin_area){.pages = twin->pages, .count = twin->view_pages};
}

static ptwin_area trial_of(const ptwin *twin) {
    return (ptwin_area){.pages = twin->pages + twin->view_pages, .count = twin->view_pages};
}

static ptwin_area whole_of(const ptwin *twin) {
    return (ptwin_area){.pages = twin->pages, .count = twin->view_pages * PTWIN_VIEWS};
}

static void copy_true(const ptwin *twin) {
    memcpy(trial_of(twin).pages, twin->pages, twin->view_pages * sizeof *twin->pages);
}

static void put_zeros(const ptwin *twin) {
    memset(twin->pages, 0, whole_of(twin).count * sizeof *twin->pages);
}

static int64_t put_plain_memory(const ptwin *twin) {
    return twin->sys->map(twin->context, whole_of(twin), PTWIN_NO_FILE, PTWIN_KIND_PLAIN);
}

static bool map_views(ptwin *twin, int32_t file) {
    const ptwin_sys *sys = twin->sys;
    if (sys->resize(twin->context, file, twin->view_pages * sizeof *twin->pages) != 0) {
        return false;
    }
    if (sys->map(twin->context, true_of(twin), file, PTWIN_KIND_TRUE) == 0 &&
        sys->map(twin->context, trial_of(twin), file, PTWIN_KIND_TRIAL) == 0) {
        return true;
    }
    if (put_plain_memory(twin) != 0) {
        twin->pages = NULL;
        twin->view_pages = 0;
        twin->state = PTWIN_UNUSABLE;
    }
    return false;
}

static ptwin_rc open_views(ptwin *twin) {
    const int64_t file = twin->sys->create(twin->context);
    if (file < 0 || file > INT32_MAX) {
        return PTWIN_E_SYSTEM;
    }
    const bool mapped = map_views(twin, file & INT32_MAX);
    twin->sys->close(twin->context, file & INT32_MAX);
    if (!mapped) {
        return PTWIN_E_SYSTEM;
    }
    twin->state = PTWIN_RESTS;
    return PTWIN_OK;
}

ptwin_rc ptwin_open(ptwin *twin, const ptwin_sys *sys, void *context, ptwin_area area) {
    if (twin == NULL) {
        return PTWIN_E_ARG;
    }
    *twin = (ptwin){.sys = sys, .context = context, .pages = area.pages, .view_pages = area.count / PTWIN_VIEWS};
    if (sys == NULL || !has_all_calls(sys) || !has_two_halves(area)) {
        return PTWIN_E_ARG;
    }
    return sys->page_bytes(context) == PTWIN_PAGE_BYTES ? open_views(twin) : PTWIN_E_SYSTEM;
}

ptwin_rc ptwin_open_real(ptwin *twin, ptwin_area area) {
    return ptwin_open(twin, &ptwin_sys_libc, NULL, area);
}

ptwin_rc ptwin_open_copy(ptwin *twin, ptwin_area area) {
    if (twin == NULL) {
        return PTWIN_E_ARG;
    }
    *twin = (ptwin){.pages = area.pages, .view_pages = area.count / PTWIN_VIEWS};
    if (!has_two_halves(area)) {
        return PTWIN_E_ARG;
    }
    put_zeros(twin);
    twin->state = PTWIN_RESTS;
    return PTWIN_OK;
}

static bool is_gone(const ptwin *twin) {
    return twin == NULL || twin->state == PTWIN_CLOSED || twin->state == PTWIN_UNUSABLE;
}

void *ptwin_true(const ptwin *twin) {
    return is_gone(twin) ? NULL : twin->pages;
}

void *ptwin_begin(ptwin *twin) {
    if (twin == NULL || twin->state != PTWIN_RESTS) {
        return NULL;
    }
    if (twin->sys == NULL) {
        copy_true(twin);
    }
    twin->state = PTWIN_TRIES;
    return trial_of(twin).pages;
}

ptwin_rc ptwin_forget(ptwin *twin) {
    if (is_gone(twin)) {
        return PTWIN_E_CLOSED;
    }
    if (twin->sys == NULL) {
        copy_true(twin);
    } else if (twin->sys->drop(twin->context, trial_of(twin)) != 0) {
        twin->state = PTWIN_SPOILED;
        return PTWIN_E_SYSTEM;
    }
    twin->state = PTWIN_RESTS;
    return PTWIN_OK;
}

ptwin_rc ptwin_close(ptwin *twin) {
    if (is_gone(twin)) {
        return PTWIN_E_CLOSED;
    }
    twin->state = PTWIN_CLOSED;
    if (twin->sys == NULL) {
        put_zeros(twin);
        return PTWIN_OK;
    }
    return put_plain_memory(twin) == 0 ? PTWIN_OK : PTWIN_E_SYSTEM;
}
