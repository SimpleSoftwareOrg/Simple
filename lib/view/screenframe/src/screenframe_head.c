#include "lib/view/screenframe/src/screenframe_work.h"

static const char head_title[] =
    ",{'id':'_head__title','component':'Text','weight':1,'juiVerbatim':true,'text':{'@path':'/_/title'}}";

static const char head_again[] =
    ",{'id':'_again','component':'Button','variant':'borderless','child':'_again__text','action':{'event':{'name':'_again','context':{}}}"
    ",'@accessibility':{'label':{'@path':'/_/again'}}}"
    ",{'id':'_again__text','component':'Text','juiVerbatim':true,'text':{'@path':'/_/read_at'}}";

static bool head_link_sound(const screenframe_link *link) {
    core_str_t start = core_str_from_cstr("https://");
    return link->words.len > 0 && link->address.len > start.len && link->address.len <= SCREENFRAME_LINK_BYTES && core_str_starts_with(link->address, start);
}

bool frame_head_sound(const screenframe_page *page) {
    if (page->read_at.len > 0 && page->title.len == 0) return false;
    if (page->link_count > SCREENFRAME_LINKS_MAX || (page->link_count > 0 && page->links == NULL)) return false;
    for (uint32_t index = 0; index < page->link_count; index++) {
        if (!head_link_sound(&page->links[index])) return false;
    }
    return true;
}

void frame_head_words(frame_work *work) {
    const screenframe_page *page = work->page;
    core_str_t none = {0};
    if (page->title.len == 0) return;
    frame_put(work->out, ",'title':", none);
    frame_put_string(work->out, page->title);
    if (page->read_at.len == 0) return;
    frame_put(work->out, ",'read_at':", none);
    frame_put_string(work->out, frame_words(work, "As of ~", page->read_at));
    frame_put(work->out, ",'again':", none);
    frame_put_string(work->out, frame_words(work, "As of ~. Read again", page->read_at));
}

void frame_head_parts(frame_work *work) {
    core_str_t none = {0};
    bool again = work->page->read_at.len > 0;
    if (work->page->title.len == 0) return;
    frame_put(work->out, ",{'id':'_head','component':'Row','align':'center','children':['_head__title'", none);
    frame_put(work->out, again ? ",'_again']}" : "]}", none);
    frame_put(work->out, head_title, none);
    if (again) frame_put(work->out, head_again, none);
}

static void head_link_id(core_buf_t *out, uint32_t index) {
    frame_put(out, "'_link__", (core_str_t){0});
    core_buf_put_u64(out, index);
}

static void head_link(core_buf_t *out, const screenframe_link *link, uint32_t index) {
    core_str_t none = {0};
    frame_put(out, ",{'id':", none);
    head_link_id(out, index);
    frame_put(out, "','component':'Button','variant':'borderless','child':", none);
    head_link_id(out, index);
    frame_put(out, "__text','action':{'functionCall':{'@call':'openUrl','args':{'url':", none);
    frame_put_string(out, link->address);
    frame_put(out, "}}}},{'id':", none);
    head_link_id(out, index);
    frame_put(out, "__text','component':'Text','text':", none);
    frame_put_string(out, link->words);
    core_buf_put_char(out, '}');
}

void frame_links_parts(frame_work *work) {
    const screenframe_page *page = work->page;
    core_str_t none = {0};
    if (page->link_count == 0) return;
    frame_put(work->out, ",{'id':'_links','component':'Column','align':'start','children':[", none);
    for (uint32_t index = 0; index < page->link_count; index++) {
        if (index > 0) core_buf_put_char(work->out, ',');
        head_link_id(work->out, index);
        core_buf_put_char(work->out, '"');
    }
    frame_put(work->out, "]}", none);
    for (uint32_t index = 0; index < page->link_count; index++) head_link(work->out, &page->links[index], index);
}
