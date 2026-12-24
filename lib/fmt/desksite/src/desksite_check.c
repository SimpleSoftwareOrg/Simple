#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/desksite/src/desksite_internal.h"

bool desksite_host_covers(core_str_t pattern, core_str_t host) {
    if (core_str_eq(pattern, host)) {
        return true;
    }
    if (!deskaddress_is_wildcard(pattern) || host.len < pattern.len) {
        return false;
    }
    core_str_t tail = {pattern.ptr + 1u, pattern.len - 1u};
    return core_str_eq((core_str_t){host.ptr + (host.len - tail.len), tail.len}, tail);
}

static bool desksite_hosts_meet(const desksite_host_t *left, const desksite_host_t *right) {
    core_str_t first = desksite_host_str(left);
    core_str_t second = desksite_host_str(right);
    return desksite_host_covers(first, second) || desksite_host_covers(second, first);
}

static bool desksite_host_twice(const desksite_host_t *list, uint32_t count) {
    for (uint32_t first = 0; first < count; first++) {
        for (uint32_t second = first + 1u; second < count; second++) {
            if (core_str_eq(desksite_host_str(&list[first]), desksite_host_str(&list[second]))) {
                return true;
            }
        }
    }
    return false;
}

static bool desksite_refused_is_allowed(const desksite_t *site) {
    for (uint32_t bad = 0; bad < site->refused_count; bad++) {
        for (uint32_t good = 0; good < site->host_count; good++) {
            if (desksite_hosts_meet(&site->refused[bad], &site->hosts[good])) {
                return true;
            }
        }
    }
    return false;
}

static bool desksite_has_own_host(const desksite_t *site) {
    for (uint32_t idx = 0; idx < site->host_count; idx++) {
        bool own = site->hosts[idx].use == DESKSITE_USE_SITE;
        if (own && !deskaddress_is_wildcard(desksite_host_str(&site->hosts[idx]))) {
            return true;
        }
    }
    return false;
}

static bool desksite_path_twice(const desksite_path_t *list, uint32_t count) {
    for (uint32_t first = 0; first < count; first++) {
        for (uint32_t second = first + 1u; second < count; second++) {
            if (core_str_eq(desksite_path_str(&list[first]), desksite_path_str(&list[second]))) {
                return true;
            }
        }
    }
    return false;
}

static bool desksite_never_takes_path(const desksite_t *site) {
    for (uint32_t bad = 0; bad < site->never_count; bad++) {
        core_str_t never = desksite_path_str(&site->never[bad]);
        for (uint32_t good = 0; good < site->path_count; good++) {
            if (desksite_path_meets_never(desksite_path_str(&site->paths[good]), never)) {
                return true;
            }
        }
    }
    return false;
}

static bool desksite_form_outside(const desksite_t *site) {
    for (uint32_t idx = 0; idx < site->form_count; idx++) {
        if (desksite_judge_path(site, desksite_path_str(&site->forms[idx])) != DESKSITE_PATH_ALLOWED) {
            return true;
        }
    }
    return false;
}

bool desksite_name_listed(const desksite_text_t *list, uint32_t count, core_str_t name) {
    for (uint32_t idx = 0; idx < count; idx++) {
        if (desknames_same(desksite_text_str(&list[idx]), name)) {
            return true;
        }
    }
    return false;
}

static desksite_rc desksite_check_names(const desksite_t *site) {
    for (uint32_t idx = 0; idx < site->forbidden_count; idx++) {
        if (desksite_name_listed(site->forbidden, idx, desksite_text_str(&site->forbidden[idx]))) {
            return DESKSITE_DUPLICATE;
        }
    }
    for (uint32_t idx = 0; idx < site->untargeted_count; idx++) {
        core_str_t name = desksite_text_str(&site->untargeted[idx]);
        if (desksite_name_listed(site->untargeted, idx, name)) {
            return DESKSITE_DUPLICATE;
        }
        if (desksite_name_listed(site->forbidden, site->forbidden_count, name)) {
            return DESKSITE_CONFLICT;
        }
    }
    return DESKSITE_OK;
}

static bool desksite_has_twins(const desksite_t *site) {
    if (desksite_host_twice(site->hosts, site->host_count) || desksite_host_twice(site->refused, site->refused_count)) {
        return true;
    }
    return desksite_path_twice(site->paths, site->path_count) || desksite_path_twice(site->never, site->never_count) ||
           desksite_path_twice(site->forms, site->form_count);
}

desksite_rc desksite_check_whole(const desksite_t *site) {
    if (site->path_count == 0 || !desksite_has_own_host(site)) {
        return DESKSITE_INCOMPLETE;
    }
    if (desksite_has_twins(site)) {
        return DESKSITE_DUPLICATE;
    }
    if (desksite_refused_is_allowed(site) || desksite_never_takes_path(site) || desksite_form_outside(site)) {
        return DESKSITE_CONFLICT;
    }
    return desksite_check_names(site);
}
