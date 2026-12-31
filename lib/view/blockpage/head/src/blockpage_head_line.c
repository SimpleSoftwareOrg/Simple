#include "lib/view/blockpage/head/blockpage_head_line.h"

#include "lib/view/blockpage/rename/blockpage_put.h"
#include "lib/view/blockpage/words/blockpage_words.h"
#include "lib/view/screenframe/screenframe_put.h"

static const core_str_t line_none = {0};

static const char line_again[] =
    ",{'id':'_again_row','component':'Column','juiRows':true,'children':['_again']}"
    ",{'id':'_again','component':'Button','variant':'borderless','child':'_again__t','action':{'event':{'name':'_again'}}"
    ",'@accessibility':{'label':{'@path':'/_/again'}}}"
    ",{'id':'_again__t','component':'Text','variant':'caption','juiTone':'quiet','juiVerbatim':true,'text':{'@path':'/_/as_of'}}";

static const char line_back[] =
    ",{'id':'_back','component':'Button','variant':'borderless','child':'_back__in','@accessibility':{'label':";

static const char line_back_tail[] =
    ",{'id':'_back_row','component':'Column','juiRows':true,'children':['_back']}"
    ",{'id':'_back__in','component':'Row','align':'center','children':['_back__sign','_back__t']}"
    ",{'id':'_back__sign','component':'Icon','name':'arrowBack'},{'id':'_back__t','component':'Text','juiVerbatim':true,'text':";

static const char line_day[] = ",{'id':'_head__day','component':'Row','align':'center','children':['_title']}";

static void line_said(core_buf_t *out, core_buf_t *words, const char *before, const blockpage_head_line *line) {
    core_buf_truncate(words, 0);
    core_buf_put_str(words, core_str_from_cstr(before));
    blockpage_clean(words, line->back_says, line->title_bytes);
    frame_put_string(out, core_buf_str(words));
    core_buf_put_char(out, '}');
}

static void line_back_button(core_buf_t *out, core_buf_t *words, const blockpage_head_line *line) {
    if (line->back_address.len == 0) return;
    frame_put(out, line_back, line_none);
    line_said(out, words, "Back to ", line);
    blockpage_go(out, "_back", line->back_address);
    frame_put(out, line_back_tail, line_none);
    line_said(out, words, "", line);
}

static void line_one(core_buf_t *out, const blockpage_head_line *line) {
    const char *head = line->back_address.len > 0
        ? ",{'id':'_head','component':'Column','children':['_head__top','_head__day']}"
          ",{'id':'_head__top','component':'Row','align':'center','justify':'spaceBetween','children':['_back_row'"
        : ",{'id':'_head','component':'Row','align':'center','children':['_title'";
    frame_put(out, head, line_none);
    frame_put(out, line->dated ? ",'_again_row']}" : "]}", line_none);
    if (line->back_address.len > 0) frame_put(out, line_day, line_none);
}

void blockpage_head_line_parts(core_buf_t *out, core_buf_t *words, const blockpage_head_line *line) {
    line_one(out, line);
    frame_put(out, ",{'id':'_title','component':'Text','weight':1,'text':{'@path':'/_/title'}}", line_none);
    if (line->dated) frame_put(out, line_again, line_none);
    line_back_button(out, words, line);
}
