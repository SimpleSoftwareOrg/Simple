#include <string.h>

#include "lib/view/screenquestion/src/screenquestion_work.h"

static const char ask_pictures_path[] = "/screens/pictures/";
static const char ask_path_letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._=,/-";

bool ask_hex(core_str_t text, size_t letters) {
    if (text.len != letters) return false;
    for (size_t index = 0; index < letters; index++) {
        unsigned char letter = (unsigned char)text.ptr[index];
        bool digit = letter >= '0' && letter <= '9';
        if (!digit && (letter < 'a' || letter > 'f')) return false;
    }
    return true;
}

static bool judge_proved(core_str_t address) {
    core_str_t path = core_str_from_cstr(ask_pictures_path);
    size_t head = path.len + SCREENQUESTION_PROOF_LETTERS + 1;
    if (address.len <= head || !core_str_starts_with(address, path)) return false;
    if (!ask_hex((core_str_t){.ptr = address.ptr + path.len, .len = SCREENQUESTION_PROOF_LETTERS}, SCREENQUESTION_PROOF_LETTERS)) return false;
    if (address.ptr[head - 1] != '/' || core_str_find(address, core_str_from_cstr("..")) < address.len) return false;
    for (size_t index = head; index < address.len; index++) {
        if (memchr(ask_path_letters, address.ptr[index], sizeof ask_path_letters - 1) == NULL) return false;
    }
    return true;
}

static bool judge_signs(ask_work *work, core_str_t words, core_str_t place) {
    screenframe_showing showing = screenframe_judge(&work->asks->letters, words);
    if (showing == SCREENFRAME_HIDDEN) ask_no(work, SCREENQUESTION_NO_HIDDEN, "There are hidden signs in ~.", place);
    if (showing == SCREENFRAME_CANNOT) ask_no(work, SCREENQUESTION_NO_SIGNS, "There are signs in ~ that cannot be shown here yet.", place);
    return showing == SCREENFRAME_SHOWN;
}

static bool judge_one_line(core_str_t words) {
    return words.len == 0 || memchr(words.ptr, '\n', words.len) == NULL;
}

static bool judge_words(ask_work *work, core_str_t words, const char *name) {
    const screenquestion *asks = work->asks;
    core_str_t place = core_str_from_cstr(name);
    if (!judge_signs(work, words, place)) return false;
    bool one = judge_one_line(words);
    bool fits = !screenframe_long(&asks->letters, words, asks->line);
    if (!one) ask_no(work, SCREENQUESTION_NO_SIGNS, "There is more than one line in ~.", place);
    if (!fits) ask_no(work, SCREENQUESTION_NO_ROOM, "There are more words in ~ than fit here.", place);
    return one && fits;
}

static bool judge_plain(const ask_work *work, core_str_t words) {
    const screenquestion *asks = work->asks;
    if (!work->judges || screenframe_empty(&asks->letters, words) || !judge_one_line(words)) return false;
    return screenframe_judge(&asks->letters, words) == SCREENFRAME_SHOWN && !screenframe_long(&asks->letters, words, asks->line);
}

static bool judge_fact(ask_work *work, uint32_t item) {
    const screenquestion_fact *fact = &work->asks->facts[item];
    const ask_fact *known = ask_fact_of(item);
    if (fact->state == SCREENQUESTION_NONE && known->none != NULL && fact->words.len == 0) return true;
    bool there = fact->state == SCREENQUESTION_THERE && !screenframe_empty(&work->asks->letters, fact->words);
    if (there) return judge_words(work, fact->words, known->label);
    ask_no(work, SCREENQUESTION_NO_FACT, "~ could not be read just now.", core_str_from_cstr(known->label));
    return false;
}

static void judge_warnings(ask_work *work) {
    const screenquestion *asks = work->asks;
    core_str_t none = {0};
    if (asks->warning_count > SCREENQUESTION_WARNINGS_MAX) ask_no(work, SCREENQUESTION_NO_ROOM, "There are more warnings than fit here.", none);
    for (uint32_t index = 0; index < asks->warning_count && index < SCREENQUESTION_WARNINGS_MAX; index++) {
        if (screenframe_empty(&asks->letters, asks->warnings[index])) {
            ask_no(work, SCREENQUESTION_NO_FACT, "A warning could not be read just now.", none);
        } else {
            ask_say(work, "~", asks->warnings[index]);
            judge_words(work, asks->warnings[index], "a warning");
        }
    }
}

static bool judge_pictures(ask_work *work) {
    const screenquestion *asks = work->asks;
    core_str_t none = {0};
    if (asks->pictures_state == SCREENQUESTION_NONE && asks->picture_count == 0) return true;
    if (asks->pictures_state != SCREENQUESTION_THERE || asks->picture_count == 0) {
        ask_no(work, SCREENQUESTION_NO_PICTURE, "This post has a picture that cannot be shown here.", none);
        return false;
    }
    if (asks->picture_count > SCREENQUESTION_PICTURES_MAX) {
        ask_no(work, SCREENQUESTION_NO_WHOLE, "This post has more pictures than fit here.", none);
        return false;
    }
    for (uint32_t index = 0; index < asks->picture_count; index++) {
        if (judge_proved(asks->pictures[index])) continue;
        ask_no(work, SCREENQUESTION_NO_PROOF, "The address of a picture is not one of ours.", none);
        return false;
    }
    return true;
}

static bool judge_text(ask_work *work) {
    const screenquestion *asks = work->asks;
    screenframe_text text = {.words = asks->text, .letters = asks->letters, .line = asks->line, .part = asks->part};
    if (screenframe_empty(&asks->letters, asks->text)) {
        ask_no(work, SCREENQUESTION_NO_TEXT, "This post has no text. A post without text is not sent.", (core_str_t){0});
        return false;
    }
    if (!judge_signs(work, asks->text, core_str_from_cstr("the text"))) return false;
    if (screenframe_text_part(&text, &work->room, &work->text)) return true;
    work->text = (screenframe_part){0};
    ask_no(work, SCREENQUESTION_NO_SAME_TEXT, "The text does not fit on this page letter by letter.", (core_str_t){0});
    return false;
}

static bool judge_item(ask_work *work, uint32_t item) {
    if (item == SCREENQUESTION_PICTURES) return judge_pictures(work);
    if (!work->judges) return false;
    return item == SCREENQUESTION_TEXT ? judge_text(work) : judge_fact(work, item);
}

static bool judge_given(const screenquestion *asks, uint32_t item) {
    if (item == SCREENQUESTION_PICTURES) return asks->picture_count > 0 || asks->pictures_state == SCREENQUESTION_THERE;
    if (item == SCREENQUESTION_TEXT) return asks->text.len > 0;
    return asks->facts[item].state != SCREENQUESTION_FAILED || asks->facts[item].words.len > 0;
}

static void judge_items(ask_work *work) {
    bool foreign = false;
    for (uint32_t item = 0; item < SCREENQUESTION_ITEMS; item++) {
        if (ask_needs(work, item)) {
            if (judge_item(work, item)) work->sound |= 1U << item;
        } else {
            foreign = foreign || judge_given(work->asks, item);
        }
    }
    if (foreign) ask_no(work, SCREENQUESTION_NO_DEED, "This page was given something that does not belong to this question.", (core_str_t){0});
}

static void judge_told(ask_work *work) {
    const screenquestion *asks = work->asks;
    core_str_t none = {0};
    if (work->deed->needs == 0) ask_no(work, SCREENQUESTION_NO_DEED, "This page does not know what Yes would do.", none);
    if (judge_plain(work, asks->left_out)) {
        ask_no(work, SCREENQUESTION_NO_WHOLE, "Not on this page: ~.", asks->left_out);
    } else if (!asks->whole || asks->left_out.len > 0) {
        ask_no(work, SCREENQUESTION_NO_WHOLE, "Something that belongs to this is not on this page.", none);
    }
    if (ask_hex(asks->hash, SCREENQUESTION_HASH_LETTERS)) return;
    ask_no(work, SCREENQUESTION_NO_HASH, "This page does not know exactly what would be approved.", none);
}

static void judge_page(ask_work *work) {
    const screenquestion *asks = work->asks;
    bool line = asks->line >= SCREENFRAME_LINE_LEAST && asks->line <= SCREENFRAME_LINE_MOST;
    work->judges = screenframe_letters_known(&asks->letters) && line;
    if (!screenframe_letters_known(&asks->letters)) {
        ask_no(work, SCREENQUESTION_NO_BUNDLE, "This page is out of date. Load it again. Nothing was sent.", (core_str_t){0});
    } else if (!line) {
        ask_no(work, SCREENQUESTION_NO_LINE, "The letters are too large for this window.", (core_str_t){0});
    } else {
        judge_words(work, asks->person, "your name");
        judge_warnings(work);
    }
}

static void judge_right(ask_work *work) {
    core_str_t names = judge_plain(work, work->asks->approvers) ? work->asks->approvers : (core_str_t){0};
    if (work->asks->may) return;
    work->asked->why |= SCREENQUESTION_NO_RIGHT;
    if (ask_waits(work)) {
        work->waits = ask_words(work, names.len == 0 ? work->deed->nobody : work->deed->who, names);
    } else {
        ask_say(work, names.len == 0 ? "You cannot do this." : "Only ~ can do this.", names);
    }
}

static bool judge_yes(ask_work *work) {
    uint32_t needs = work->deed->needs;
    bool all = needs != 0 && work->sound == needs;
    if (!all && ask_open(work)) ask_no(work, SCREENQUESTION_NO_FACT, "Something that belongs to this could not be read just now.", (core_str_t){0});
    return all && work->asked->why == 0;
}

void ask_judge(ask_work *work) {
    judge_page(work);
    judge_told(work);
    judge_items(work);
    judge_right(work);
    work->asked->part = work->text.parts == 0 ? 1 : work->asks->part;
    work->asked->parts = work->text.parts == 0 ? 1 : work->text.parts;
    if (work->asked->part < work->asked->parts) work->asked->why |= SCREENQUESTION_NO_LAST_PART;
    work->yes = judge_yes(work);
}
