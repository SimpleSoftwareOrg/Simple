#include "lib/view/screenframe/screenframe_put.h"
#include "lib/view/screenquestion/src/screenquestion_work.h"

bool ask_needs(const ask_work *work, uint32_t item) {
    return (work->deed->needs >> item & 1U) == 1U;
}

bool ask_sound(const ask_work *work, uint32_t item) {
    return !work->bare && (work->sound >> item & 1U) == 1U;
}

bool ask_open(const ask_work *work) {
    return (work->asked->why & ~(uint32_t)SCREENQUESTION_NO_LAST_PART) == 0;
}

bool ask_waits(const ask_work *work) {
    return (work->asked->why & ~(uint32_t)SCREENQUESTION_NO_LAST_PART) == SCREENQUESTION_NO_RIGHT;
}

bool ask_offers_next(const ask_work *work) {
    return work->asked->part < work->asked->parts;
}

core_str_t ask_words(ask_work *work, const char *pattern, core_str_t name) {
    size_t from = core_buf_len(&work->words);
    for (const char *letter = pattern; *letter != '\0'; letter++) {
        if (*letter == '~') {
            core_buf_put_str(&work->words, name);
        } else {
            core_buf_put_char(&work->words, *letter);
        }
    }
    if (core_buf_overflow(&work->words)) work->full = true;
    return (core_str_t){.ptr = work->words.data + from, .len = core_buf_len(&work->words) - from};
}

void ask_say(ask_work *work, const char *pattern, core_str_t name) {
    if (work->say_count == ASK_SAYS_MAX) work->full = true;
    if (work->full) return;
    core_str_t words = ask_words(work, pattern, name);
    if (work->full) return;
    work->says[work->say_count] = words;
    work->say_count++;
}

void ask_no(ask_work *work, screenquestion_no why, const char *pattern, core_str_t name) {
    work->asked->why |= (uint32_t)why;
    ask_say(work, pattern, name);
}

static void ask_lines(ask_work *work) {
    core_str_t none = {0};
    core_buf_init(work->out, work->bytes, SCREENFRAME_LINES_MAX);
    if (work->asks->shown.len > 0) {
        frame_put(work->out, "{'version':'1.0','deleteSurface':{'surfaceId':", none);
        frame_put_string(work->out, work->asks->shown);
        frame_put(work->out, "}}\n", none);
    }
    frame_put(work->out, "{'version':'1.0','createSurface':{'surfaceId':'ask',", none);
    frame_put(work->out, "'catalogId':'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json'}}\n", none);
    frame_put(work->out, "{'version':'1.0','updateDataModel':{'surfaceId':'ask','value':", none);
    ask_data(work);
    frame_put(work->out, "}}\n{'version':'1.0','updateComponents':{'surfaceId':'ask','components':[", none);
    ask_parts(work);
    frame_put(work->out, "]}}\n", none);
}

static bool ask_fits(const ask_work *work, core_arena_t *arena) {
    screenframe_room room;
    if (work->full || core_buf_overflow(work->out) || core_buf_overflow(&work->words)) return false;
    return screenframe_room_of(&room, core_buf_str(work->out), arena) && screenframe_room_enough(&room);
}

static void ask_bare(ask_work *work) {
    work->bare = true;
    work->yes = false;
    work->full = false;
    work->say_count = 0;
    work->text = (screenframe_part){0};
    work->waits = (core_str_t){0};
    core_buf_init(&work->words, work->words.data, ASK_WORDS_BYTES);
    *work->asked = (screenquestion_asked){.why = work->asked->why, .part = 1, .parts = 1};
    ask_no(work, SCREENQUESTION_NO_ROOM, "This does not fit on the page.", (core_str_t){0});
}

static bool ask_written(ask_work *work, core_arena_t *arena) {
    ask_judge(work);
    ask_lines(work);
    if (ask_fits(work, arena)) return true;
    ask_bare(work);
    ask_lines(work);
    return ask_fits(work, arena);
}

static bool ask_ready(ask_work *work, core_arena_t *arena) {
    char *words = core_arena_alloc(arena, ASK_WORDS_BYTES, 1);
    char *room = core_arena_alloc(arena, ASK_TEXT_BYTES, 1);
    work->bytes = core_arena_alloc(arena, SCREENFRAME_LINES_MAX, 1);
    if (words == NULL || room == NULL || work->bytes == NULL) return false;
    if (screenframe_empty(&work->asks->letters, work->asks->person) || !ask_hex(work->asks->number, SCREENQUESTION_NUMBER_LETTERS)) return false;
    return core_buf_init(&work->words, words, ASK_WORDS_BYTES) && core_buf_init(&work->room, room, ASK_TEXT_BYTES);
}

static bool ask_drawn(const ask_work *work) {
    return !work->yes || (work->filled == work->deed->needs && work->bound == work->deed->needs);
}

bool screenquestion_write(core_buf_t *lines, screenquestion_asked *asked, const screenquestion *question, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    ask_work *work = core_arena_alloc(arena, sizeof *work, _Alignof(ask_work));
    core_buf_t out = {0};
    *asked = (screenquestion_asked){0};
    core_buf_truncate(lines, 0);
    if (work == NULL) return false;
    *work = (ask_work){.asks = question, .deed = ask_deed_of(question->deed), .asked = asked, .out = &out};
    bool good = ask_ready(work, arena) && ask_written(work, arena) && ask_drawn(work);
    if (good) core_buf_put_str(lines, core_buf_str(&out));
    good = good && !core_buf_overflow(lines);
    asked->offers_yes = good && work->yes;
    if (!good) core_buf_truncate(lines, 0);
    return core_arena_reset_to(arena, mark) && good;
}
