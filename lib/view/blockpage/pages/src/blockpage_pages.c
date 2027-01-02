#include "lib/view/blockpage/pages/blockpage_pages.h"

#include "lib/view/blockpage/words/blockpage_words.h"
#include "lib/view/screenframe/screenframe_put.h"

enum { BLOCKPAGE_PAGES_NUM_BYTES = 16 };

static const core_str_t blockpage_pages_none = {0};

static void blockpage_pages_clean_put(core_buf_t *out, core_buf_t *words, core_str_t text) {
    core_buf_truncate(words, 0);
    blockpage_clean(words, text, BLOCKPAGE_PAGES_TITLE_BYTES);
    frame_put_string(out, core_buf_str(words));
}

static void blockpage_pages_label(core_buf_t *out, core_buf_t *words, const blockpage_pages_item *item) {
    core_buf_truncate(words, 0);
    blockpage_clean(words, item->title, BLOCKPAGE_PAGES_TITLE_BYTES);
    core_buf_put_str(words, core_str_from_cstr(", "));
    blockpage_clean(words, item->says, BLOCKPAGE_PAGES_TITLE_BYTES);
    if (item->badge > 0) {
        core_buf_put_str(words, core_str_from_cstr(", "));
        core_buf_put_u64(words, item->badge);
    }
    frame_put(out, ",'@accessibility':{'label':", blockpage_pages_none);
    frame_put_string(out, core_buf_str(words));
    core_buf_put_char(out, '}');
}

static void blockpage_pages_go(core_buf_t *out, core_str_t address) {
    frame_put(out, ",'action':{'event':{'name':'_go.", blockpage_pages_none);
    core_buf_put_str(out, address);
    frame_put(out, "'}}}", blockpage_pages_none);
}

static void blockpage_pages_ends(core_buf_t *out, core_str_t number, uint32_t badge) {
    if (badge > 0) frame_put(out, ",'_page__~__n'", number);
    frame_put(out, ",'_page__~__go']}", number);
    if (badge == 0) return;
    frame_put(out, ",{'id':'_page__~__n','component':'Text','juiTone':'warning','text':'", number);
    core_buf_put_u64(out, badge);
    frame_put(out, "'}", number);
}

static void blockpage_pages_with_line(core_buf_t *out, core_buf_t *words, core_str_t number, const blockpage_pages_item *item) {
    frame_put(out, ",{'id':'_page__~__in','component':'Row','align':'center','children':['_page__~__text'", number);
    blockpage_pages_ends(out, number, item->badge);
    frame_put(out, ",{'id':'_page__~__text','component':'Column','weight':1,'children':['_page__~__t','_page__~__s']}", number);
    frame_put(out, ",{'id':'_page__~__t','component':'Text','juiVerbatim':true,'text':", number);
    blockpage_pages_clean_put(out, words, item->title);
    frame_put(out, "},{'id':'_page__~__s','component':'Text','variant':'caption','juiTone':'quiet','juiVerbatim':true,'text':", number);
    blockpage_pages_clean_put(out, words, item->says);
    core_buf_put_char(out, '}');
}

static void blockpage_pages_plain(core_buf_t *out, core_buf_t *words, core_str_t number, const blockpage_pages_item *item) {
    frame_put(out, ",{'id':'_page__~__in','component':'Row','align':'center','children':['_page__~__t'", number);
    blockpage_pages_ends(out, number, item->badge);
    frame_put(out, ",{'id':'_page__~__t','component':'Text','weight':1,'juiVerbatim':true,'text':", number);
    blockpage_pages_clean_put(out, words, item->title);
    core_buf_put_char(out, '}');
}

void blockpage_pages_head(core_buf_t *out, uint32_t count) {
    uint32_t limit = count < BLOCKPAGE_PAGES_MAX ? count : BLOCKPAGE_PAGES_MAX;
    if (out == NULL || limit == 0) return;
    frame_put(out, ",{'id':'_pages','component':'Card','child':'_pages__in'}", blockpage_pages_none);
    frame_put(out, ",{'id':'_pages__in','component':'Column','juiRows':true,'children':[", blockpage_pages_none);
    for (uint32_t index = 0; index < limit; index++) {
        frame_put(out, index == 0 ? "'_page__" : ",'_page__", blockpage_pages_none);
        core_buf_put_u64(out, index);
        core_buf_put_char(out, '"');
    }
    frame_put(out, "]}", blockpage_pages_none);
}

void blockpage_pages_row(core_buf_t *out, core_buf_t *words, uint32_t index, const blockpage_pages_item *item) {
    char num_bytes[BLOCKPAGE_PAGES_NUM_BYTES];
    core_buf_t num_buf;
    if (out == NULL || words == NULL || item == NULL || !core_buf_init(&num_buf, num_bytes, sizeof num_bytes)) return;
    core_buf_put_u64(&num_buf, index);
    core_str_t number = core_buf_str(&num_buf);
    bool has_says = item->show_says && blockpage_says(item->says);
    frame_put(out, ",{'id':'_page__~','component':'Button','variant':'borderless','child':'_page__~__in'", number);
    if (has_says) blockpage_pages_label(out, words, item);
    blockpage_pages_go(out, item->address);
    if (has_says) blockpage_pages_with_line(out, words, number, item);
    else blockpage_pages_plain(out, words, number, item);
    frame_put(out, ",{'id':'_page__~__go','component':'Icon','name':'arrowForward','juiTone':'quiet'}", number);
}
