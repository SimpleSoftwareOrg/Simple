#include <string.h>

#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/desksite/src/desksite_internal.h"

static const char *const desksite_use_words[DESKSITE_USE_COUNT] = {
    "site",
    "style",
    "script",
    "font",
    "picture",
    "data",
};

static const char *const desksite_focus_words[DESKSITE_FOCUS_COUNT] = {
    "unknown",
    "stays",
    "moves",
};

static bool desksite_ident_byte(unsigned char byte, bool first) {
    if (byte >= 'a' && byte <= 'z') {
        return true;
    }
    return !first && ((byte >= '0' && byte <= '9') || byte == '_');
}

static bool desksite_ident_valid(core_str_t word) {
    if (word.len < (size_t)DESKSITE_NAME_MIN || word.len > (size_t)DESKSITE_NAME_MAX) {
        return false;
    }
    for (size_t idx = 0; idx < word.len; idx++) {
        if (!desksite_ident_byte((unsigned char)word.ptr[idx], idx == 0)) {
            return false;
        }
    }
    return true;
}

static desksite_rc desksite_read_header(desksite_t *site, core_str_t rest) {
    core_str_t name = {NULL, 0};
    if (!desksite_take_word(&rest, &name) || rest.len == 0) {
        return DESKSITE_BAD_SYNTAX;
    }
    if (!desksite_ident_valid(name)) {
        return DESKSITE_BAD_NAME;
    }
    if (!core_str_eq(rest, core_str_from_cstr("1"))) {
        return DESKSITE_BAD_VERSION;
    }
    memcpy(site->name, name.ptr, name.len);
    site->name_len = name.len;
    site->format_ver = (uint32_t)DESKSITE_FORMAT_VER;
    return DESKSITE_OK;
}

static bool desksite_text_valid(core_str_t text) {
    size_t bad_at = 0;
    return text.len > 0 && text.len <= (size_t)DESKSITE_TEXT_MAX && desknames_valid(text, &bad_at);
}

static bool desksite_take_reason(core_str_t *rest) {
    core_str_t reason = {NULL, 0};
    return desksite_take_quoted(rest, &reason) && rest->len == 0 && desksite_text_valid(reason);
}

static desksite_rc desksite_put_host(desksite_host_t *host, core_str_t name) {
    size_t bad_at = 0;
    if (name.len > (size_t)DESKSITE_HOST_MAX || deskaddress_host_pattern(name, &bad_at) != DESKADDRESS_GOOD) {
        return DESKSITE_BAD_HOST;
    }
    memcpy(host->name, name.ptr, name.len);
    host->len = name.len;
    return DESKSITE_OK;
}

static desksite_rc desksite_read_use(core_str_t *rest, size_t *use) {
    core_str_t word = {NULL, 0};
    size_t found = 0;
    if (!desksite_take_word(rest, &word)) {
        return DESKSITE_BAD_SYNTAX;
    }
    if (!desksite_find_word(desksite_use_words, DESKSITE_USE_COUNT, word, &found)) {
        return DESKSITE_BAD_USE;
    }
    *use = found;
    return DESKSITE_OK;
}

static desksite_rc desksite_read_host(desksite_t *site, core_str_t rest) {
    core_str_t name = {NULL, 0};
    if (site->host_count >= (uint32_t)DESKSITE_HOSTS_MAX) {
        return DESKSITE_TOO_MANY;
    }
    desksite_host_t *host = &site->hosts[site->host_count];
    if (!desksite_take_quoted(&rest, &name)) {
        return DESKSITE_BAD_SYNTAX;
    }
    desksite_rc reason = desksite_put_host(host, name);
    if (reason == DESKSITE_OK) {
        reason = desksite_read_use(&rest, &host->use);
    }
    if (reason != DESKSITE_OK) {
        return reason;
    }
    site->host_count++;
    return desksite_take_reason(&rest) ? DESKSITE_OK : DESKSITE_BAD_REASON;
}

static desksite_rc desksite_read_refuse(desksite_t *site, core_str_t rest) {
    core_str_t name = {NULL, 0};
    if (site->refused_count >= (uint32_t)DESKSITE_REFUSED_MAX) {
        return DESKSITE_TOO_MANY;
    }
    if (!desksite_take_quoted(&rest, &name)) {
        return DESKSITE_BAD_SYNTAX;
    }
    desksite_rc reason = desksite_put_host(&site->refused[site->refused_count], name);
    if (reason != DESKSITE_OK) {
        return reason;
    }
    site->refused_count++;
    return desksite_take_reason(&rest) ? DESKSITE_OK : DESKSITE_BAD_REASON;
}

static desksite_rc desksite_put_path(desksite_path_t *path, core_str_t text) {
    if (text.len > (size_t)DESKSITE_PATH_MAX || !desksite_path_is_normal(text)) {
        return DESKSITE_BAD_PATH;
    }
    memcpy(path->text, text.ptr, text.len);
    path->len = text.len;
    return DESKSITE_OK;
}

static desksite_rc desksite_read_path(desksite_path_t *list, uint32_t *count, uint32_t most, core_str_t rest) {
    if (*count >= most) {
        return DESKSITE_TOO_MANY;
    }
    desksite_rc reason = desksite_put_path(&list[*count], rest);
    if (reason == DESKSITE_OK) {
        *count += 1u;
    }
    return reason;
}

static desksite_rc desksite_read_form(desksite_t *site, core_str_t rest) {
    core_str_t path = {NULL, 0};
    size_t found = 0;
    uint32_t place = site->form_count;
    if (!desksite_take_word(&rest, &path)) {
        return DESKSITE_BAD_SYNTAX;
    }
    desksite_rc reason = desksite_read_path(site->forms, &site->form_count, DESKSITE_FORMS_MAX, path);
    if (reason != DESKSITE_OK) {
        return reason;
    }
    if (!desksite_find_word(desksite_focus_words, DESKSITE_FOCUS_COUNT, rest, &found)) {
        return DESKSITE_BAD_FOCUS;
    }
    site->forms[place].focus = found;
    return DESKSITE_OK;
}

static desksite_rc desksite_read_text(desksite_text_t *list, uint32_t *count, uint32_t most, core_str_t *rest) {
    core_str_t text = {NULL, 0};
    if (*count >= most) {
        return DESKSITE_TOO_MANY;
    }
    if (!desksite_take_quoted(rest, &text)) {
        return DESKSITE_BAD_SYNTAX;
    }
    if (text.len > (size_t)DESKSITE_TEXT_MAX || !desksite_text_valid(text)) {
        return DESKSITE_BAD_NAME;
    }
    memcpy(list[*count].text, text.ptr, text.len);
    list[*count].len = text.len;
    *count += 1u;
    return DESKSITE_OK;
}

static desksite_rc desksite_read_forbidden(desksite_t *site, core_str_t rest) {
    desksite_rc reason = desksite_read_text(site->forbidden, &site->forbidden_count, DESKSITE_FORBIDDEN_MAX, &rest);
    if (reason != DESKSITE_OK) {
        return reason;
    }
    return rest.len == 0 ? DESKSITE_OK : DESKSITE_BAD_SYNTAX;
}

static desksite_rc desksite_read_untargeted(desksite_t *site, core_str_t rest) {
    desksite_rc reason = desksite_read_text(site->untargeted, &site->untargeted_count, DESKSITE_UNTARGETED_MAX, &rest);
    if (reason != DESKSITE_OK) {
        return reason;
    }
    return desksite_take_reason(&rest) ? DESKSITE_OK : DESKSITE_BAD_REASON;
}

desksite_rc desksite_read_record(desksite_t *site, size_t record, core_str_t rest) {
    switch (record) {
        case DESKSITE_RECORD_HEADER:
            return desksite_read_header(site, rest);
        case DESKSITE_RECORD_HOST:
            return desksite_read_host(site, rest);
        case DESKSITE_RECORD_REFUSE:
            return desksite_read_refuse(site, rest);
        case DESKSITE_RECORD_PATH:
            return desksite_read_path(site->paths, &site->path_count, DESKSITE_PATHS_MAX, rest);
        case DESKSITE_RECORD_NEVER:
            return desksite_read_path(site->never, &site->never_count, DESKSITE_NEVER_MAX, rest);
        case DESKSITE_RECORD_FORBIDDEN:
            return desksite_read_forbidden(site, rest);
        case DESKSITE_RECORD_UNTARGETED:
            return desksite_read_untargeted(site, rest);
        default:
            return desksite_read_form(site, rest);
    }
}
