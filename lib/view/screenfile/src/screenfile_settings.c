#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/view/screenfile/src/screenfile_internal.h"

enum { SETTINGS_NUMBER_MOST = 65535 };

static const char settings_keys[] = "key title counts first least most step choices read";

static void settings_choices(screenfile_work *work, const json_value_t *given, screenblock_setting *setting) {
    const json_value_t *list = screenfile_list(work, given, "choices", SCREENDOC_CHOICES_MAX);
    size_t count = json_len(list);
    const char **choices = screenfile_room(work, (count + 1) * sizeof *choices, _Alignof(const char *));
    if (choices == NULL) return;
    for (size_t index = 0; index < count; index++) choices[index] = screenfile_kept(work, screenfile_text(json_at(list, index)));
    setting->choices = choices;
    setting->choice_count = core_at_most_u8(count, SCREENDOC_CHOICES_MAX);
    setting->kind = SCREENBLOCK_CHOICE;
}

static void settings_one(screenfile_work *work, const json_value_t *given, screenblock_setting *setting) {
    screenfile_keys(work, given, settings_keys);
    setting->key = screenfile_word(work, given, (screenfile_field){.key = "key", .most = SCREENFILE_NAME_BYTES, .needed = true});
    setting->title = screenfile_word(work, given, (screenfile_field){.key = "title", .most = SCREENFILE_TITLE_BYTES, .needed = true});
    setting->counting_word = screenfile_word(work, given, (screenfile_field){.key = "counts", .most = SCREENFILE_NAME_BYTES});
    setting->first = screenfile_word(work, given, (screenfile_field){.key = "first", .most = SCREENDOC_ARGUMENT_BYTES, .needed = true});
    if (screenfile_get(given, "choices") != NULL) {
        settings_choices(work, given, setting);
    } else if (screenfile_get(given, "read") != NULL) {
        setting->read = screenfile_word(work, given, (screenfile_field){.key = "read", .most = SCREENDOC_ARGUMENT_BYTES, .needed = true});
        setting->kind = SCREENBLOCK_FROM_READ;
    } else {
        setting->least = screenfile_count(work, given, "least", SETTINGS_NUMBER_MOST);
        setting->most = screenfile_count(work, given, "most", SETTINGS_NUMBER_MOST);
        setting->step = screenfile_get(given, "step") == NULL ? 1 : screenfile_count(work, given, "step", SETTINGS_NUMBER_MOST);
        setting->kind = SCREENBLOCK_NUMBER;
    }
    if (work->good && !screenblock_setting_sound(setting)) screenfile_say(work, "first", "or the limits or choices of this setting do not fit.");
}

void screenfile_settings(screenfile_work *work, const json_value_t *root, screenfile_block *block) {
    const json_value_t *list = screenfile_list(work, root, "settings", PAGEBLOCKS_SETTINGS);
    size_t count = json_len(list);
    if (count == 0) return;
    screenblock_setting *settings = screenfile_room(work, count * sizeof *settings, _Alignof(screenblock_setting));
    if (settings == NULL) return;
    for (size_t index = 0; index < count; index++) {
        screenfile_at(work, "settings", index);
        settings_one(work, json_at(list, index), &settings[index]);
    }
    screenfile_at(work, "", 0);
    block->row.settings = settings;
    block->row.setting_count = core_at_most_u8(count, PAGEBLOCKS_SETTINGS);
}
