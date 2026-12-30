#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/view/screenblock/src/screenblock_internal.h"
#include "lib/view/screenline/screenline.h"

enum { CHOICES_LEAST = 2 };

static const char screenblock_value_bytes[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";

static bool screenblock_one_word(core_str_t value) {
    if (value.len == 0 || value.len > SCREENLINE_VALUE_MAX) return false;
    for (size_t index = 0; index < value.len; index++) {
        const core_str_t byte = {.ptr = value.ptr + index, .len = 1};
        if (core_str_find(core_str_from_cstr(screenblock_value_bytes), byte) == CORE_NPOS) return false;
    }
    return true;
}

static bool screenblock_number_takes(const screenblock_setting *setting, core_str_t value) {
    uint64_t number = 0;
    if (value.len > 1 && value.ptr[0] == '0') return false;
    if (!core_parse_u64(value, &number) || number < setting->least || number > setting->most) return false;
    return (number - setting->least) % setting->step == 0;
}

static bool screenblock_choice_takes(const screenblock_setting *setting, core_str_t value) {
    for (uint32_t index = 0; index < setting->choice_count; index++) {
        if (core_str_eq(core_str_from_cstr(setting->choices[index]), value)) return true;
    }
    return false;
}

static bool screenblock_value_takes(const screenblock_setting *setting, core_str_t value) {
    if (!screenblock_one_word(value)) return false;
    if (setting->kind == SCREENBLOCK_NUMBER) return screenblock_number_takes(setting, value);
    return setting->kind == SCREENBLOCK_CHOICE ? screenblock_choice_takes(setting, value) : true;
}

static bool screenblock_number_sound(const screenblock_setting *setting) {
    if (setting->choices != NULL || setting->read != NULL || core_str_from_cstr(setting->counting_word).len == 0) return false;
    return setting->least < setting->most && setting->step > 0;
}

static bool screenblock_choice_sound(const screenblock_setting *setting) {
    if (setting->choices == NULL || setting->choice_count < CHOICES_LEAST || setting->read != NULL) return false;
    for (uint32_t index = 0; index < setting->choice_count; index++) {
        if (!screenblock_one_word(core_str_from_cstr(setting->choices[index]))) return false;
    }
    return true;
}

static bool screenblock_kind_sound(const screenblock_setting *setting) {
    switch (setting->kind) {
    case SCREENBLOCK_NUMBER: return screenblock_number_sound(setting);
    case SCREENBLOCK_CHOICE: return screenblock_choice_sound(setting);
    case SCREENBLOCK_FROM_READ: return setting->choices == NULL && core_str_from_cstr(setting->read).len > 0;
    default: return false;
    }
}

bool screenblock_setting_sound(const screenblock_setting *setting) {
    core_str_t title = core_str_from_cstr(setting->title);
    if (!screenline_is_name(core_str_from_cstr(setting->key)) || title.len == 0 || title.len > SCREENBLOCK_TITLE_BYTES) return false;
    return screenblock_kind_sound(setting) && screenblock_value_takes(setting, core_str_from_cstr(setting->first));
}

static void screenblock_say_number(const screenblock_setting *setting, core_buf_t *sentence) {
    core_buf_put_str(sentence, core_str_from_cstr(" takes "));
    core_buf_put_u64(sentence, setting->least);
    core_buf_put_str(sentence, core_str_from_cstr(" to "));
    core_buf_put_u64(sentence, setting->most);
    core_buf_put_char(sentence, ' ');
    core_buf_put_str(sentence, core_str_from_cstr(setting->counting_word));
    if (setting->step == 1) return;
    core_buf_put_str(sentence, core_str_from_cstr(", in steps of "));
    core_buf_put_u64(sentence, setting->step);
}

static void screenblock_say_choice(const screenblock_setting *setting, core_buf_t *sentence) {
    core_buf_put_str(sentence, core_str_from_cstr(" takes "));
    for (uint32_t index = 0; index < setting->choice_count; index++) {
        if (index > 0) core_buf_put_str(sentence, core_str_from_cstr(index + 1u == setting->choice_count ? " or " : ", "));
        core_buf_put_str(sentence, core_str_from_cstr(setting->choices[index]));
    }
}

static void screenblock_say(const screenblock_setting *setting, core_buf_t *sentence) {
    core_buf_put_char(sentence, '"');
    core_buf_put_str(sentence, core_str_from_cstr(setting->title));
    core_buf_put_char(sentence, '"');
    if (setting->kind == SCREENBLOCK_NUMBER) {
        screenblock_say_number(setting, sentence);
    } else if (setting->kind == SCREENBLOCK_CHOICE) {
        screenblock_say_choice(setting, sentence);
    } else {
        core_buf_put_str(sentence, core_str_from_cstr(" takes one entry of its list"));
    }
    core_buf_put_char(sentence, '.');
}

bool screenblock_setting_takes(const screenblock_setting *setting, core_str_t value, core_buf_t *sentence) {
    if (setting == NULL || !screenblock_setting_sound(setting)) return false;
    if (screenblock_value_takes(setting, value)) return true;
    screenblock_say(setting, sentence);
    return false;
}
