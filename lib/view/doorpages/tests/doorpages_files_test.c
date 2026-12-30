#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/doorpages/doorpages.h"

static const char *const expected_addresses[DOORPAGES_FILES] = {
    "/door",
    "/door/add",
    "/door/act/",
    "/door/waiting",
    "/door/invite",
    "/door/door.js",
    "/door/door.css",
};

static const char *const expected_types[DOORPAGES_FILES] = {
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/javascript; charset=utf-8",
    "text/css; charset=utf-8",
};

static const char *const forbidden_words[] = {
    "http:",
    "https:",
    "<iframe",
    " style=",
    "<style",
    " onclick",
    "innerHTML",
    "outerHTML",
    "insertAdjacentHTML",
    "document.write",
    "eval(",
};

static const char expected_headers[] =
    "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'\r\n"
    "Content-Security-Policy: form-action 'none'; frame-ancestors 'none'; base-uri 'none'\r\n"
    "Content-Security-Policy: require-trusted-types-for 'script'; trusted-types 'none'\r\n"
    "Permissions-Policy: publickey-credentials-get=(self), publickey-credentials-create=(self)\r\n"
    "Cache-Control: no-store\r\n"
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n";

static void check_zeroed_file(ctest_t *test, const doorpages_file *file) {
    CHECK(test, file->address == NULL);
    CHECK(test, file->type == NULL);
    CHECK(test, file->bytes == NULL);
    CHECK(test, file->len == 0);
    CHECK(test, !file->number_behind);
}

static void t_each_address_has_its_file(ctest_t *test) {
    doorpages_file file = {0};
    for (uint32_t index = 0; index < DOORPAGES_FILES; index++) {
        CHECK(test, doorpages_at(index, &file));
        CHECK_EQ_STR(test, file.address, expected_addresses[index]);
        CHECK_EQ_STR(test, file.type, expected_types[index]);
        CHECK(test, file.bytes != NULL);
        CHECK(test, file.len > 0);
        CHECK(test, file.number_behind == (index == 2));
    }
    CHECK(test, !doorpages_at(DOORPAGES_FILES, &file));
    check_zeroed_file(test, &file);
    CHECK(test, !doorpages_at(0, NULL));
}

static void t_no_file_names_an_outside_address(ctest_t *test) {
    doorpages_file file = {0};
    size_t forbidden_count = sizeof forbidden_words / sizeof forbidden_words[0];
    for (uint32_t index = 0; index < DOORPAGES_FILES; index++) {
        CHECK(test, doorpages_at(index, &file));
        core_str_t text = {.ptr = (const char *)file.bytes, .len = file.len};
        for (size_t word = 0; word < forbidden_count; word++) {
            CHECK_EQ_U64(test, core_str_find(text, core_str_from_cstr(forbidden_words[word])), CORE_NPOS);
        }
    }
}

typedef struct rgba_color {
    double red;
    double green;
    double blue;
    double alpha;
} rgba_color;

typedef struct contrast_pair {
    const char *text_rule;
    const char *back_rule;
} contrast_pair;

static const contrast_pair contrast_pairs[] = {
    {"html, body", "html, body"},
    {"input", "input"},
    {"button", "button"},
    {"#refuse", "button"},
    {"html, body", "#text"},
    {"html, body", "li"},
    {"li a", "li"},
    {".meta", "li"},
    {"dt", "html, body"},
    {"#next", "html, body"},
};

static bool hex_digit(char byte, double *value) {
    if (byte >= '0' && byte <= '9') {
        *value = (double)(byte - '0');
        return true;
    }
    if (byte >= 'a' && byte <= 'f') {
        *value = (double)(10 + byte - 'a');
        return true;
    }
    if (byte >= 'A' && byte <= 'F') {
        *value = (double)(10 + byte - 'A');
        return true;
    }
    return false;
}

static bool parse_hex_color(core_str_t raw, rgba_color *color) {
    if (raw.len != 4 && raw.len != 7) return false;
    if (raw.ptr[0] != '#') return false;
    double parts[6] = {0};
    size_t digits = raw.len - 1;
    for (size_t index = 0; index < digits; index++) {
        if (!hex_digit(raw.ptr[1 + index], &parts[index])) return false;
    }
    if (digits == 3) {
        color->red = parts[0] * 17.0;
        color->green = parts[1] * 17.0;
        color->blue = parts[2] * 17.0;
    } else {
        color->red = parts[0] * 16.0 + parts[1];
        color->green = parts[2] * 16.0 + parts[3];
        color->blue = parts[4] * 16.0 + parts[5];
    }
    color->alpha = 1.0;
    return true;
}

static bool read_decimal(core_str_t *slice, double *value) {
    *slice = core_str_trim(*slice);
    size_t index = 0;
    bool seen = false;
    double whole = 0.0;
    while (index < slice->len && slice->ptr[index] >= '0' && slice->ptr[index] <= '9') {
        whole = whole * 10.0 + (double)(slice->ptr[index] - '0');
        index++;
        seen = true;
    }
    double scale = 1.0;
    if (index < slice->len && slice->ptr[index] == '.') {
        index++;
        while (index < slice->len && slice->ptr[index] >= '0' && slice->ptr[index] <= '9') {
            whole = whole * 10.0 + (double)(slice->ptr[index] - '0');
            scale *= 10.0;
            index++;
            seen = true;
        }
    }
    if (!seen) return false;
    *value = whole / scale;
    slice->ptr += index;
    slice->len -= index;
    return true;
}

static bool read_channel(core_str_t *slice, double *value, bool comma) {
    if (!read_decimal(slice, value)) return false;
    *slice = core_str_trim(*slice);
    if (!comma) return true;
    if (slice->len == 0 || slice->ptr[0] != ',') return false;
    slice->ptr++;
    slice->len--;
    return true;
}

static bool parse_rgba_color(core_str_t raw, rgba_color *color) {
    if (!core_str_starts_with(raw, core_str_from_cstr("rgba("))) return false;
    if (raw.len < 6 || raw.ptr[raw.len - 1] != ')') return false;
    core_str_t rest = {.ptr = raw.ptr + 5, .len = raw.len - 6};
    double parts[4] = {0};
    for (size_t index = 0; index < 4; index++) {
        if (!read_channel(&rest, &parts[index], index < 3)) return false;
    }
    if (rest.len != 0) return false;
    color->red = parts[0];
    color->green = parts[1];
    color->blue = parts[2];
    color->alpha = parts[3];
    return color->alpha >= 0.0 && color->alpha <= 1.0;
}

static bool parse_css_color(core_str_t raw, rgba_color *color) {
    raw = core_str_trim(raw);
    if (raw.len == 0) return false;
    if (raw.ptr[0] == '#') return parse_hex_color(raw, color);
    return parse_rgba_color(raw, color);
}

static double fifth_root(double target) {
    double low = 0.0;
    double high = 1.0;
    for (uint32_t step = 0; step < 48; step++) {
        double mid = (low + high) * 0.5;
        double fifth = mid * mid * mid * mid * mid;
        if (fifth < target) {
            low = mid;
        } else {
            high = mid;
        }
    }
    return (low + high) * 0.5;
}

static double linear_channel(double channel) {
    double value = channel / 255.0;
    if (value <= 0.04045) return value / 12.92;
    double base = (value + 0.055) / 1.055;
    double squared = base * base;
    return squared * fifth_root(squared);
}

static double color_luminance(rgba_color color) {
    return 0.2126 * linear_channel(color.red) +
           0.7152 * linear_channel(color.green) +
           0.0722 * linear_channel(color.blue);
}

static double contrast_ratio(rgba_color front, rgba_color back) {
    double keep = 1.0 - front.alpha;
    rgba_color mixed = {
        .red = front.red * front.alpha + back.red * keep,
        .green = front.green * front.alpha + back.green * keep,
        .blue = front.blue * front.alpha + back.blue * keep,
        .alpha = 1.0,
    };
    double lum_first = color_luminance(mixed);
    double lum_second = color_luminance(back);
    double bright = lum_first > lum_second ? lum_first : lum_second;
    double dim = lum_first > lum_second ? lum_second : lum_first;
    return (bright + 0.05) / (dim + 0.05);
}

static bool brace_slice(core_str_t text, size_t start, core_str_t *inner) {
    if (start >= text.len || text.ptr[start] != '{') return false;
    uint32_t depth = 1;
    for (size_t index = start + 1; index < text.len; index++) {
        if (text.ptr[index] == '{') depth++;
        if (text.ptr[index] == '}') {
            depth--;
            if (depth == 0) {
                inner->ptr = text.ptr + start + 1;
                inner->len = index - start - 1;
                return true;
            }
        }
    }
    return false;
}

static bool name_boundary(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == ';' || byte == '{';
}

static bool find_property(core_str_t block, const char *name, core_str_t *value) {
    core_str_t needle = core_str_from_cstr(name);
    size_t offset = 0;
    while (offset < block.len) {
        core_str_t tail = {.ptr = block.ptr + offset, .len = block.len - offset};
        size_t hit = core_str_find(tail, needle);
        if (hit == CORE_NPOS) return false;
        size_t pos = offset + hit;
        size_t after = pos + needle.len;
        bool left_ok = pos == 0 || name_boundary(block.ptr[pos - 1]);
        if (left_ok && after < block.len && block.ptr[after] == ':') {
            core_str_t raw = {.ptr = block.ptr + after + 1, .len = block.len - after - 1};
            core_str_t head = {0};
            (void)core_str_split_once(raw, core_str_from_cstr(";"), &head, NULL);
            *value = core_str_trim(head);
            return value->len > 0;
        }
        offset = pos + 1;
    }
    return false;
}

static bool find_rule_block(core_str_t css, const char *selector, core_str_t *block) {
    core_str_t needle = core_str_from_cstr(selector);
    size_t offset = 0;
    while (offset < css.len) {
        core_str_t tail = {.ptr = css.ptr + offset, .len = css.len - offset};
        size_t hit = core_str_find(tail, needle);
        if (hit == CORE_NPOS) return false;
        size_t pos = offset + hit;
        bool line_start = pos == 0 || css.ptr[pos - 1] == '\n';
        size_t after = pos + needle.len;
        if (line_start && after + 1 < css.len && css.ptr[after] == ' ' && css.ptr[after + 1] == '{') {
            return brace_slice(css, after + 1, block);
        }
        offset = pos + 1;
    }
    return false;
}

static bool resolve_color(core_str_t scheme, core_str_t raw, rgba_color *color) {
    raw = core_str_trim(raw);
    if (!core_str_starts_with(raw, core_str_from_cstr("var("))) {
        return parse_css_color(raw, color);
    }
    if (raw.len < 6 || raw.ptr[raw.len - 1] != ')') return false;
    core_str_t var_name = core_str_trim((core_str_t){.ptr = raw.ptr + 4, .len = raw.len - 5});
    if (var_name.len == 0) return false;
    core_str_t resolved = {0};
    char key[32] = {0};
    if (var_name.len >= sizeof key) return false;
    memcpy(key, var_name.ptr, var_name.len);
    key[var_name.len] = '\0';
    if (!find_property(scheme, key, &resolved)) return false;
    return parse_css_color(resolved, color);
}

static void check_scheme_contrast(ctest_t *test, core_str_t css, core_str_t scheme) {
    size_t count = sizeof contrast_pairs / sizeof contrast_pairs[0];
    for (size_t index = 0; index < count; index++) {
        core_str_t text_block = {0};
        core_str_t back_block = {0};
        core_str_t text_raw = {0};
        core_str_t back_raw = {0};
        rgba_color text_color = {0};
        rgba_color back_color = {0};
        CHECK(test, find_rule_block(css, contrast_pairs[index].text_rule, &text_block));
        CHECK(test, find_rule_block(css, contrast_pairs[index].back_rule, &back_block));
        CHECK(test, find_property(text_block, "color", &text_raw));
        CHECK(test, find_property(back_block, "background", &back_raw));
        CHECK(test, resolve_color(scheme, text_raw, &text_color));
        CHECK(test, resolve_color(scheme, back_raw, &back_color));
        CHECK(test, back_color.alpha == 1.0);
        CHECK(test, contrast_ratio(text_color, back_color) >= 4.5);
    }
}

static void t_text_colours_have_enough_contrast(ctest_t *test) {
    doorpages_file file = {0};
    CHECK(test, doorpages_at(6, &file));
    core_str_t css = {.ptr = (const char *)file.bytes, .len = file.len};
    core_str_t light_scheme = {0};
    core_str_t dark_media = {0};
    core_str_t dark_scheme = {0};
    CHECK(test, find_rule_block(css, ":root", &light_scheme));
    CHECK(test, find_rule_block(css, "@media (prefers-color-scheme: dark)", &dark_media));
    size_t root_pos = core_str_find(dark_media, core_str_from_cstr(":root {"));
    CHECK(test, root_pos != CORE_NPOS);
    CHECK(test, brace_slice(dark_media, root_pos + 6, &dark_scheme));
    check_scheme_contrast(test, css, light_scheme);
    check_scheme_contrast(test, css, dark_scheme);
}

static void t_the_headers_close_the_page(ctest_t *test) {
    CHECK_EQ_STR(test, doorpages_headers, expected_headers);
}

CTEST_SUITE("doorpages_files",
            {"each_address_has_its_file", t_each_address_has_its_file},
            {"no_file_names_an_outside_address", t_no_file_names_an_outside_address},
            {"text_colours_have_enough_contrast", t_text_colours_have_enough_contrast},
            {"the_headers_close_the_page", t_the_headers_close_the_page})
