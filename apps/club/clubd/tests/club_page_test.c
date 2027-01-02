#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/club_later.h"
#include "apps/club/clubd/club_line.h"
#include "apps/club/clubd/club_notes.h"
#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_pages.h"
#include "apps/club/clubd/club_press.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style.h"
#include "apps/club/clubd/club_style_wide.h"
#include "apps/club/clubd/club_typed.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/io/reqtime/sums/timesums.h"
#include "lib/view/drawnsigns/drawnsigns.h"
#include "lib/view/screenframe/screenframe.h"

enum { CLUB_VERSION_SIGNS = 12, CLUB_PRELOADS = 3 };

static core_str_t club_html(void) { return (core_str_t){.ptr = (const char *)clubd_club_page, .len = clubd_club_page_len}; }
static core_str_t club_js(void) { return (core_str_t){.ptr = (const char *)clubd_club_script, .len = clubd_club_script_len}; }
static core_str_t club_later(void) { return (core_str_t){.ptr = (const char *)clubd_club_later, .len = clubd_club_later_len}; }
static core_str_t club_press(void) { return (core_str_t){.ptr = (const char *)clubd_club_press, .len = clubd_club_press_len}; }
static core_str_t club_notes(void) { return (core_str_t){.ptr = (const char *)clubd_club_notes, .len = clubd_club_notes_len}; }
static core_str_t club_pages(void) { return (core_str_t){.ptr = (const char *)clubd_club_pages, .len = clubd_club_pages_len}; }
static core_str_t club_line(void) { return (core_str_t){.ptr = (const char *)clubd_club_line, .len = clubd_club_line_len}; }
static core_str_t club_typed(void) { return (core_str_t){.ptr = (const char *)clubd_club_typed, .len = clubd_club_typed_len}; }
static core_str_t club_css(void) { return (core_str_t){.ptr = (const char *)clubd_club_style, .len = clubd_club_style_len}; }

static size_t club_next(core_str_t text, const char *words, size_t from) {
    size_t len = strlen(words);
    for (size_t place = from; place + len <= text.len; place++) {
        if (memcmp(text.ptr + place, words, len) == 0) return place;
    }
    return text.len;
}

static uint32_t club_count(core_str_t text, const char *words) {
    uint32_t found = 0;
    for (size_t place = club_next(text, words, 0); place < text.len; place = club_next(text, words, place + 1)) found++;
    return found;
}

static bool club_fits(size_t len, size_t limit) {
    return len > 0 && len <= limit;
}

static void t_the_files_of_the_club_page_stay_small(ctest_t *test) {
    CHECK(test, club_fits(clubd_club_page_len, 4096));
    CHECK(test, club_fits(clubd_club_script_len, 35328));
    CHECK(test, club_fits(clubd_club_press_len, 10752));
    CHECK(test, club_fits(clubd_club_notes_len, 5632));
    CHECK(test, club_fits(clubd_club_pages_len, 58368));
    CHECK(test, club_fits(clubd_club_line_len, 14336));
    CHECK(test, club_fits(clubd_club_typed_len, 20480));
    CHECK(test, club_fits(clubd_club_later_len, 26624));
    CHECK(test, club_fits(clubd_club_style_len, 8192));
}

static const char *const club_never[] = {"http:", "https:", "\"//", "url(", "@import", "<style", "style=", "onclick", "onload", "innerHTML",
                                         "outerHTML", "insertAdjacentHTML", "document.write", "eval(", "new Function",
                                         "sessionStorage", "indexedDB", "document.cookie", "serviceWorker", "caches", "clipboard", "console."};

static void t_the_club_page_names_no_other_address_and_keeps_nothing(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_never / sizeof club_never[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_html(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_js(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_later(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_press(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_notes(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_pages(), club_never[index]), strcmp(club_never[index], "indexedDB") == 0 ? 1 : 0);
        if (index >= 2) CHECK_EQ_U64(test, club_count(club_line(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_typed(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_css(), club_never[index]), 0);
    }
    CHECK_EQ_U64(test, club_count(club_pages(), "const ask = indexedDB.open(\"frames\", 1);"), 1);
    CHECK_EQ_U64(test, club_count(club_line(), "http:"), 1);
    CHECK_EQ_U64(test, club_count(club_line(), "https:"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "localStorage") + club_count(club_css(), "localStorage"), 0);
    CHECK_EQ_U64(test, club_count(club_later(), "localStorage") + club_count(club_press(), "localStorage"), 0);
    CHECK_EQ_U64(test, club_count(club_js(), "localStorage") + club_count(club_pages(), "localStorage"), 0);
    CHECK_EQ_U64(test, club_count(club_line(), "localStorage") + club_count(club_typed(), "localStorage"), 0);
}

static const char *const club_keeps[] = {"localStorage.setItem(`was.${number}`, text);", "localStorage.getItem(`was.${number}`) === text",
                                         "localStorage.removeItem(`was.${number}`);", "if (!key.startsWith(\"was.\")) continue;"};

static const char *const club_note_shape[] = {"const note = { t: Date.now(), m: h.me ?? me ?? \"\", p: h.at, ",
                                              "n: String((named === true ? h.title : kind) ?? \"\").slice(0, 80), s };"};

static void t_the_script_keeps_only_the_notes_of_presses(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_keeps / sizeof club_keeps[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_notes(), club_keeps[index]), 1);
    }
    for (size_t index = 0; index < sizeof club_note_shape / sizeof club_note_shape[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_note_shape[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(club_notes(), "localStorage.setItem"), 1);
}

static void t_the_club_page_loads_only_its_own_script_and_style(ctest_t *test) {
    CHECK_EQ_U64(test, club_count(club_html(), "<script"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<script type=\"module\" src=\"/app/000000000000/club.js\"></script>"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<link rel=\"stylesheet\" href=\"/app/000000000000/club.css\">"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "src=\""), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<link rel=\"modulepreload\" href=\"/app/000000000000/press.js\">"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<link rel=\"modulepreload\" href=\"/app/000000000000/notes.js\">"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "pages.js"), 0);
    CHECK_EQ_U64(test, club_count(club_html(), "line.js"), 0);
    CHECK_EQ_U64(test, club_count(club_html(), "href=\""), 3 + CLUB_PRELOADS);
    CHECK_EQ_U64(test, club_count(club_html(), "000000000000"), 4);
}

static bool club_version_same(core_str_t first, core_str_t text, size_t place) {
    return place + first.len < text.len && memcmp(first.ptr, text.ptr + place, first.len) == 0 && text.ptr[place + first.len] == '/';
}

static void t_the_version_of_the_renderer_stands_in_one_file(ctest_t *test) {
    core_str_t page = club_html();
    size_t first = club_next(page, "<meta name=\"jui\" content=\"/ui/", 0);
    uint32_t named = 0;
    CHECK(test, first < page.len);
    core_str_t version = {.ptr = page.ptr + club_next(page, "/ui/", first) + 4, .len = CLUB_VERSION_SIGNS};
    for (size_t place = club_next(page, "/ui/", 0); place < page.len; place = club_next(page, "/ui/", place + 1)) {
        CHECK(test, club_version_same(version, page, place + 4));
        named++;
    }
    CHECK_EQ_U64(test, named, 1 + CLUB_PRELOADS);
    CHECK_EQ_U64(test, club_count(page, "rel=\"modulepreload\" href=\"/ui/"), CLUB_PRELOADS);
    CHECK_EQ_U64(test, club_count(club_js(), "/ui/") + club_count(club_css(), "/ui/"), 0);
}

static void t_the_signs_of_the_renderer_in_use_are_known(ctest_t *test) {
    core_str_t page = club_html();
    size_t place = club_next(page, "/ui/", 0) + 4;
    CHECK(test, place + CLUB_VERSION_SIGNS <= page.len);
    if (place + CLUB_VERSION_SIGNS > page.len) return;
    CHECK(test, drawnsigns_of((core_str_t){.ptr = page.ptr + place, .len = CLUB_VERSION_SIGNS}) != NULL);
}

typedef struct club_part {
    const char *asked;
    const char *marked;
} club_part;

static const club_part club_parts[] = {{"byId(\"stage\")", " id=\"stage\""},
                                       {"byId(\"screen\")", " id=\"screen\""},
                                       {"byId(\"notice\")", " id=\"notice\""},
                                       {"byId(\"notice-text\")", " id=\"notice-text\""},
                                       {"byId(\"notice-link\")", " id=\"notice-link\""},
                                       {"byId(\"notice-ok\")", " id=\"notice-ok\""}};

static void t_every_part_the_script_looks_for_is_on_the_page(ctest_t *test) {
    uint32_t asked = 0;
    for (size_t index = 0; index < sizeof club_parts / sizeof club_parts[0]; index++) {
        asked += club_count(club_js(), club_parts[index].asked);
        CHECK_EQ_U64(test, club_count(club_html(), club_parts[index].marked), 1);
    }
    CHECK_EQ_U64(test, club_count(club_js(), "byId("), asked);
    CHECK_EQ_U64(test, club_count(club_js(), "getElementById("), 1);
}

static const char *const club_words[] = {"\"Loading\"",
                                         "\"Still loading. Keep this page open.\"",
                                         "\"Your sign-in is over.\"",
                                         "\"Sign in again\"",
                                         "\"Connecting again.\"",
                                         "\"No connection.\"",
                                         "` You see how it was at ${clock}.`",
                                         "\"The picture was lost. Tap the page to bring it back, or load it again.\"",
                                         "\"Some of this page could not be shown. Load it again. If it stays like this, ask Claude.\""};

static void t_the_script_has_words_for_every_trouble(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_words / sizeof club_words[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_words[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(club_html(), ">Loading</p>"), 1);
}

static const char *const club_asks[] = {"`/look?at=${goal.at}${holding()}&${layoutQuery()}",
                                        "[p.surface, p.stamp, ...p.weight].join(\".\")",
                                        "{ signs: 1, unsent: 2, left: 3, other: 4, refused: 5, lost: 6, broken: 7, package: 8 }",
                                        "document.querySelector(\"meta[name=\\\"jui\\\"]\").content"};

static const char *const club_pages_asks[] = {"\"X-Requested-With\": \"XMLHttpRequest\"", "(felt ? { Felt: felt, ...links } : {})",
                                              "redirect: \"manual\"", "cache: \"no-store\""};

static const char *const club_js_asks[] = {"\"X-Requested-With\": \"XMLHttpRequest\"", "(said ? { Felt: said, ...later.links?.(said) } : {})",
                                           "redirect: \"manual\"", "cache: full ? \"default\" : \"no-store\""};

static void t_the_script_asks_as_the_server_reads(ctest_t *test) {
    char limits[96];
    int len = snprintf(limits, sizeof limits, "const ROOM_ALL = [%d, %d, %d, %d];", SCREENFRAME_ALL_COMPONENTS,
                       SCREENFRAME_ALL_VALUES, SCREENFRAME_ALL_BYTES, SCREENFRAME_ALL_KEPT);
    CHECK(test, len > 0 && (size_t)len < sizeof limits);
    if (len > 0 && (size_t)len < sizeof limits) CHECK_EQ_U64(test, club_count(club_pages(), limits), 1);
    for (size_t index = 0; index < sizeof club_asks / sizeof club_asks[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_asks[index]), 1);
    }
    for (size_t index = 0; index < sizeof club_pages_asks / sizeof club_pages_asks[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_js_asks[index]), 1);
        CHECK_EQ_U64(test, club_count(club_pages(), club_pages_asks[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(club_js(), " fetch("), 1);
    CHECK_EQ_U64(test, club_count(club_pages(), " fetch("), 1);
}

static const char *const club_buttons[] = {"if (name === \"_again\") look();",
                                           "if (name === \"_signin\") reload();",
                                           "if (/^_(next|first)$/.test(name)) listed(name, context, tag);",
                                           "const at = carried(plain(top().at) + (name === \"_next\" ? `?after=${list ?? source}.${after}` : \"\"));",
                                           "if (name.startsWith(\"_go\")) go(name.slice(4) || context.to, tag, context?.turn);",
                                           "if (name === \"_try\") trial?.listed(context.open);",
                                           "if (name.startsWith(\"_back\")) goBack(name.slice(6), tag);",
                                           "if (/^[a-z]+\\./.test(name)) filled(action);"};

static void t_every_button_of_the_server_does_something(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_buttons / sizeof club_buttons[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_buttons[index]), 1);
    }
}

static const char *const club_steps[] = {"  settled();\n  const stop = asking = joined?.stop ?? new AbortController();\n",
                                         ("  const extra = { parse: true, at: goal.at, layout: sentLayout, trial: Boolean(goal.turn), open: open() };\n"
                                          "  const answer = await (joined ? withPair((pair) => pair.read(joined, extra).catch(() => null)) : "
                                          "request(sent, stop, 0, undefined, tag, extra));\n"
                                          "  trial = await tools;\n"
                                          "  if (seq !== navSeq || stop !== asking) return felt(\"ended\", tag, \"left\");\n  settled();\n"),
                                         "function settled() {\n  asking?.abort();\n  asking = null;\n  stopT(retry);\n"};

static void t_a_press_during_a_look_ends_it_and_a_late_answer_is_dropped(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_steps / sizeof club_steps[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_steps[index]), 1);
    }
}

static void t_the_renderer_gets_no_address_it_could_send_its_recording_to(ctest_t *test) {
    CHECK_EQ_U64(test, club_count(club_js(), "replay:") + club_count(club_js(), "actions:") + club_count(club_js(), "stream:"), 0);
    CHECK_EQ_U64(test, club_count(club_js(), "startJui("), 1);
    CHECK_EQ_U64(test, club_count(club_js(), "page: true"), 1);
}

static core_str_t club_body(core_str_t script, const char *head) {
    size_t start = club_next(script, head, 0);
    size_t end = club_next(script, "\n}\n", start);
    if (start >= script.len || end >= script.len) return (core_str_t){.ptr = "", .len = 0};
    return (core_str_t){.ptr = script.ptr + start, .len = end - start + 2};
}

static void t_the_script_asks_about_emoji(ctest_t *test) {
    core_str_t script = club_js();
    CHECK_EQ_U64(test, club_count(script, "&emoji=1"), 1);
    CHECK_EQ_U64(test, club_count(script, "${emoji ? \"&emoji=1\" : \"\"}"), 1);
    CHECK(test, club_next(script, "&ground=", 0) < club_next(script, "&emoji=1", 0));
    CHECK(test, club_next(script, "&emoji=1", 0) < club_next(script, "&trouble=", 0));
    CHECK_EQ_U64(test, club_count(script, "const emoji ="), 0);
    CHECK_EQ_U64(test, club_count(script, "let emoji = null, quietSince"), 1);
    CHECK_EQ_U64(test, club_count(script, "signs.js"), 0);
    CHECK_EQ_U64(test, club_count(club_later(), "signs.js"), 1);
    CHECK_EQ_U64(test, club_count(script, "navigator.userAgent") + club_count(club_later(), "navigator.userAgent"), 0);
    CHECK_EQ_U64(test, club_count(script, "document.fonts") + club_count(club_later(), "document.fonts"), 0);
    CHECK_EQ_U64(test, club_count(script, "queryLocalFonts") + club_count(club_later(), "queryLocalFonts"), 0);
}

static const char club_colours_text[] =
    "function colours() {\n"
    "  try {\n"
    "    const pen = new OffscreenCanvas(32, 24).getContext(\"2d\", { willReadFrequently: true });\n"
    "    pen.font = \"16px emoji, sans-serif\";\n"
    "    pen.fillStyle = \"#000\";\n"
    "    pen.textBaseline = \"top\";\n"
    "    const tinted = (sign) => {\n"
    "      pen.clearRect(0, 0, 32, 24);\n"
    "      pen.fillText(sign, 0, 2);\n"
    "      const data = pen.getImageData(0, 0, 32, 24).data;\n"
    "      let count = 0;\n"
    "      for (let index = 0; index < data.length; index += 4) {\n"
    "        const spread = Math.max(data[index], data[index + 1], data[index + 2])"
    " - Math.min(data[index], data[index + 1], data[index + 2]);\n"
    "        if (data[index + 3] >= 128 && spread >= 64) count++;\n"
    "      }\n"
    "      return count;\n"
    "    };\n"
    "    const one = pen.measureText(\"\\u{1F600}\").width;\n"
    "    const single = (sign) => {\n"
    "      const wide = pen.measureText(sign).width;\n"
    "      return wide > 0 && wide <= one * 1.25;\n"
    "    };\n"
    "    const signs = [\"\\u{1FAE0}\", \"\\u{1F1E7}\\u{1F1EC}\","
    " \"\\u{1FAF1}\\u{1F3FB}\\u200D\\u{1FAF2}\\u{1F3FC}\"];\n"
    "    return tinted(\"A\") === 0 && signs.every((sign) => tinted(sign) >= 12 && single(sign));\n"
    "  } catch {\n"
    "    return false;\n"
    "  }\n"
    "}";

static void t_the_emoji_check_judges_three_signs_and_their_width(ctest_t *test) {
    core_str_t body = club_body(club_later(), "function colours()");
    CHECK_EQ_MEM(test, body.ptr, body.len, club_colours_text, sizeof club_colours_text - 1);
}

static const char club_later_load_text[] =
    "async function loadLater(isOver) {\n  if (!(shown || isOver) || later || laterLost > 2) return;\n  try {\n    const mod = await import(\"./later.js\");\n"
    "    if (isOver) return mod.open();\n    if (later) return;\n    later = mod.open({";

static const char club_probe_text[] =
    "  async function probeEmoji() {\n    if (probing) return;\n    if (host.emoji() !== null) { emojiSettled = true; return; }\n    probing = true;\n"
    "    try {\n      const base = document.querySelector(\"meta[name=\\\"jui\\\"]\").content;\n      host.setEmoji(await probe(host.net, base));\n"
    "    } finally {\n      probing = false;\n      emojiSettled = true;\n"
    "      if (!host.snap().userLook && pendingMenu) offerMenu({ ...pendingMenu, layout: pendingMenu.sent ? pendingMenu.layout : host.layout() });\n"
    "    }\n  }";

static const char club_judge_text[] =
    "async function probe(request, base) {\n  const now = performance.now();\n  if (tries >= 3 || (tries > 0 && now - last < AGAIN_MS)) return null;\n"
    "  tries++;\n  last = now;\n  const answer = await request(`${base}js/signs.js`, new AbortController(), true);\n"
    "  if (!answer.ok || answer.text.length === 0) return null;\n  await idle();\n  return colours();\n}";

static const char *const club_signs_checks[] = {
    "const type = res.headers?.get?.(\"content-type\") ?? \"\";",
    "ans = !res.ok || res.redirected || !SCRIPT_TYPE.test(type) ? empty(1) : { ok: true, text: await res.text() };"};

static void t_the_emoji_claim_waits_for_the_first_picture_and_signs_file(ctest_t *test) {
    core_str_t script = club_js();
    core_str_t later = club_later();
    core_str_t judge = club_body(later, "async function probe(");
    core_str_t request_body = club_body(script, "async function request(");
    CHECK(test, request_body.len > 0);
    CHECK_EQ_U64(test, club_count(script, club_later_load_text), 1);
    CHECK_EQ_U64(test, club_count(later, club_probe_text), 1);
    CHECK_EQ_MEM(test, judge.ptr, judge.len, club_judge_text, sizeof club_judge_text - 1);
    for (size_t index = 0; index < sizeof club_signs_checks / sizeof club_signs_checks[0]; index++) {
        CHECK_EQ_U64(test, club_count(request_body, club_signs_checks[index]), 1);
    }
}

static void t_a_good_look_retries_the_emoji_probe(ctest_t *test) {
    core_str_t script = club_js();
    core_str_t later = club_later();
    core_str_t look = club_body(script, "async function look(next, tag)");
    core_str_t pictured = club_body(script, "function pictured()");
    size_t taken = club_next(look, "try { await take(answer, sent, began, tag, sentLayout, seq); if (!later) loadLater();", 0);
    CHECK(test, look.len > 0 && pictured.len > 0);
    CHECK_EQ_U64(test, club_count(later, "const AGAIN_MS = 60000;"), 1);
    CHECK_EQ_U64(test, club_count(later, "let tries = 0;\nlet last = 0;\n"), 1);
    CHECK_EQ_U64(test, club_count(script, "laterLost = 0, counted;"), 1);
    CHECK_EQ_U64(test, club_count(script, "loadLater();"), 2);
    CHECK_EQ_U64(test, club_count(later, "probeEmoji();"), 2);
    CHECK(test, club_next(pictured, "shown = true;", 0) < club_next(pictured, "loadLater();", 0));
    CHECK(test, club_next(pictured, "loadLater();", 0) < pictured.len);
    CHECK(test, taken < look.len);
}

static const char *const club_emoji_sets[] = {
    "let emoji = null, quietSince",
    "if (emoji === null) emoji = told;",
    "emoji = false;"};

static const char *const club_emoji_other[] = {"emoji ?\?=", "emoji ||=", "emoji &&=", "emoji++"};

static void t_emoji_is_set_only_in_its_three_places(ctest_t *test) {
    core_str_t script = club_js();
    CHECK_EQ_U64(test, club_count(script, "emoji = "), 3);
    for (size_t index = 0; index < sizeof club_emoji_sets / sizeof club_emoji_sets[0]; index++) {
        CHECK_EQ_U64(test, club_count(script, club_emoji_sets[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(script, "emoji="), club_count(script, "&emoji=1"));
    for (size_t index = 0; index < sizeof club_emoji_other / sizeof club_emoji_other[0]; index++) {
        CHECK_EQ_U64(test, club_count(script, club_emoji_other[index]), 0);
    }
}

static void t_a_refused_emoji_claim_is_dropped_and_retried_once(ctest_t *test) {
    core_str_t look = club_body(club_js(), "async function look(next, tag)");
    size_t claim = club_next(look, "claimed = emoji === true,", 0);
    size_t ask = club_next(look, ": request(sent, stop, 0, undefined, tag, extra));\n", 0);
    size_t drop = club_next(look, "  const asks = claimed || sent.includes(\"&was=\");\n  if (answer.status === 400 && (asks || charts)) {\n"
                                  "    if (claimed) emoji = false;\n    older ||= sent.includes(\"&was=\");\n    if (!asks) charts = \"\";\n"
                                  "    return look({ ...goal, revalidate: true }, tag);\n  }\n", 0);
    size_t refuse = club_next(look, "  if (answer.status !== 200) {\n    felt(\"ended\", tag, \"failed\"); "
                                  "refused(answer.status, answer.after); flushDeferred(); "
                                  "clear(\"failed\", answer); return settle(sent, began);\n  }\n", 0);
    CHECK(test, look.len > 0);
    CHECK(test, claim < ask && ask < drop && drop < refuse && refuse < look.len);
}

static void t_the_page_is_dark_on_every_device(ctest_t *test) {
    core_str_t start = club_body(club_js(), "async function start()");
    core_str_t wide = {.ptr = (const char *)clubd_club_style_wide, .len = clubd_club_style_wide_len};
    CHECK_EQ_U64(test, club_count(club_html(), "<meta name=\"color-scheme\" content=\"dark\">"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<meta http-equiv=\"Cross-Origin-Embedder-Policy\" content=\"require-corp\">"), 1);
    CHECK_EQ_U64(test, club_count(club_css(), "color-scheme: dark;"), 1);
    CHECK_EQ_U64(test, club_count(wide, "color-scheme: dark;"), 1);
    CHECK_EQ_U64(test, club_count(start, "theme: \"work\", scheme: \"dark\","), 1);
    CHECK_EQ_U64(test, club_count(club_js(), "scheme"), 1);
}

static void t_the_page_stays_when_the_file_for_typing_does_not_come(ctest_t *test) {
    core_str_t failing = club_body(club_js(), "function failing(message)");
    CHECK_EQ_U64(test, club_count(club_js(), "const FIELDS = /^text_input\\.js:/;"), 1);
    CHECK_EQ_U64(test, club_count(failing, "else if (shown && FIELDS.test(message.error)) trouble(\"package\");\n  else cannot();"), 1);
}

static const char *const club_press_pieces[] = {
    "import { makeNotes, makeRate } from \"./notes.js\";",
    "import { makePressLine } from \"./press.js\";",
    "import(\"./later.js\")",
    "const NO_BUTTON = \"This button does not work now. Look at the page.\";",
    "const UNSENT = \"Not sent. It waited too long.\";",
    "crypto.getRandomValues(new Uint8Array(16))",
    "if (notes.cannot) return;",
    "request(\"/press\", undefined, 0, JSON.stringify({ ...sent, who: here.me || undefined }), tag)",
    "const HARMLESS = \"knowhow.read\";",
    "if (asking || top()?.at !== h.at) { defer.push({ here: h, tag, done }); return felt(\"ended\", tag, \"left\"); }",
    "const answeredTo = (tag) => `{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"${tag}\"}}`;",
    "if (tag) { lines.push(answeredTo(tag)); if (askTag === tag) askTag = null; }",
    "const { tap, thing, seen } = context;",
    "raw = action?.metadata?.extensions?.org_simplesoftware_jui_press;",
    "const hit = /^([0-9a-f]{16})-([1-9]\\d{0,9})$/.exec(typeof raw === \"string\" ? raw : \"\");",
    "const num = hit && hit[2] < 2 ** 32 && hit[1] + (+hit[2]).toString(16).padStart(16, 0)",
    "press({ tap, thing, seen, number: num || hex() }, tag, context);",
    "tag = num ? raw : null;"};

static const char *const club_pages_fetch_pieces[] = {
    "method: \"GET\",",
    "credentials: \"same-origin\",",
    "redirect: \"manual\",",
    "cache: \"no-store\",",
    "\"X-Requested-With\": \"XMLHttpRequest\""};

static const char *const club_pages_never_pieces[] = {"POST", "keepalive", "/press", "/receipt", "Content-Type"};

static const char *const club_line_pieces[] = {
    "const LINE_MAX = 50, QUEUE_MS = 60000, SURE_MS = 120000, LOOK_MS = 1000, KEEP_MS = 600000;",
    "const WAIT_MAX = 60000, MANY_MS = 10000;",
    "const TRIES_MS = [2000, 5000, 10000, 30000], BUSY_MS = [1000, 2000, 5000, 10000];",
    "const SHUT = [400, 403, 404, 405, 413, 415], KNOWN = [\"done\", \"refused\", \"waits\", \"not_done\"];",
    "t.noted(\"refused\", t.busyWords);",
    "if (!t.keep(sent.number, note) && !note.s) {",
    "again = true;\n    if (running) return;\n    running = true;",
    "if ([401, 409, 429, 503, 0].includes(ans.status)) return (held = backOff(x, ans.status, ans.after));",
    "if (!(end === \"done\" && told)) safe(t.release, x.here, x.tag, end === \"done\", hasOn(x.here.surface));"};

static void t_the_press_script_sends_and_handles_one_press(ctest_t *test) {
    core_str_t script = club_js();
    core_str_t line = club_press();
    core_str_t press = club_body(script, "function press(sent, tag, { named, kind })");
    CHECK(test, press.len > 0);
    for (size_t index = 0; index < sizeof club_press_pieces / sizeof club_press_pieces[0]; index++) {
        CHECK_EQ_U64(test, club_count(script, club_press_pieces[index]), 1);
    }
    for (size_t index = 0; index < sizeof club_pages_fetch_pieces / sizeof club_pages_fetch_pieces[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_pages(), club_pages_fetch_pieces[index]), 1);
    }
    for (size_t index = 0; index < sizeof club_pages_never_pieces / sizeof club_pages_never_pieces[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_pages(), club_pages_never_pieces[index]), 0);
    }
    for (size_t index = 0; index < sizeof club_line_pieces / sizeof club_line_pieces[0]; index++) {
        CHECK_EQ_U64(test, club_count(line, club_line_pieces[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(press, "Done.") + club_count(line, "Done."), 0);
    CHECK_EQ_U64(test, club_count(press, "body ? LONG_MS") + club_count(line, "fetch("), 0);
    CHECK_EQ_U64(test, club_count(club_js(), "pages.js"), 0);
    CHECK_EQ_U64(test, club_count(club_js(), "line.js"), 0);
    CHECK_EQ_U64(test, club_count(club_later(), "line.js"), 0);
    CHECK_EQ_U64(test, club_count(club_pages(), "import { makeLine } from \"./line.js\";"), 1);
    CHECK_EQ_U64(test, club_count(club_pages(), "from \"./typed.js\";"), 1);
    CHECK_EQ_U64(test, club_count(club_later(), "import(\"./pages.js\")"), 0);
    CHECK_EQ_U64(test, club_count(club_pages(), "export "), 0);
    CHECK_EQ_U64(test, club_count(club_body(script, "async function request("), "body ? LONG_MS : READ_MS"), 1);
    CHECK_EQ_U64(test, club_count(script, "READ_MS = 20000;"), TIMESUMS_GIVEN_UP_US < 20000000 ? 1u : 2u);
}

CTEST_SUITE("clubd_club_page",
            {"the_press_script_sends_and_handles_one_press", t_the_press_script_sends_and_handles_one_press},
            {"the_page_is_dark_on_every_device", t_the_page_is_dark_on_every_device},
            {"the_page_stays_when_the_file_for_typing_does_not_come", t_the_page_stays_when_the_file_for_typing_does_not_come},
            {"the_files_of_the_club_page_stay_small", t_the_files_of_the_club_page_stay_small},
            {"the_club_page_names_no_other_address_and_keeps_nothing", t_the_club_page_names_no_other_address_and_keeps_nothing},
            {"the_script_keeps_only_the_notes_of_presses", t_the_script_keeps_only_the_notes_of_presses},
            {"the_club_page_loads_only_its_own_script_and_style", t_the_club_page_loads_only_its_own_script_and_style},
            {"the_version_of_the_renderer_stands_in_one_file", t_the_version_of_the_renderer_stands_in_one_file},
            {"the_signs_of_the_renderer_in_use_are_known", t_the_signs_of_the_renderer_in_use_are_known},
            {"every_part_the_script_looks_for_is_on_the_page", t_every_part_the_script_looks_for_is_on_the_page},
            {"the_script_has_words_for_every_trouble", t_the_script_has_words_for_every_trouble},
            {"the_script_asks_as_the_server_reads", t_the_script_asks_as_the_server_reads},
            {"every_button_of_the_server_does_something", t_every_button_of_the_server_does_something},
            {"a_press_during_a_look_ends_it_and_a_late_answer_is_dropped", t_a_press_during_a_look_ends_it_and_a_late_answer_is_dropped},
            {"the_renderer_gets_no_address_it_could_send_its_recording_to", t_the_renderer_gets_no_address_it_could_send_its_recording_to},
            {"the_script_asks_about_emoji", t_the_script_asks_about_emoji},
            {"the_emoji_check_judges_three_signs_and_their_width", t_the_emoji_check_judges_three_signs_and_their_width},
            {"the_emoji_claim_waits_for_the_first_picture_and_signs_file", t_the_emoji_claim_waits_for_the_first_picture_and_signs_file},
            {"a_good_look_retries_the_emoji_probe", t_a_good_look_retries_the_emoji_probe},
            {"emoji_is_set_only_in_its_three_places", t_emoji_is_set_only_in_its_three_places},
            {"a_refused_emoji_claim_is_dropped_and_retried_once", t_a_refused_emoji_claim_is_dropped_and_retried_once})
