#include <stdlib.h>
#include <string.h>

#include "lib/fmt/desksite/tests/desksite_fixture.h"

static desksite_t fuzz_site;
static desksite_t fuzz_again;
static deskplan_t fuzz_plan;
static bool fuzz_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void desksite_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void desksite_fuzz_paths(const desksite_t *site) {
    for (uint32_t idx = 0; idx < site->path_count; idx++) {
        core_str_t path = {site->paths[idx].text, site->paths[idx].len};
        desksite_fuzz_require(desksite_judge_path(site, path) == DESKSITE_PATH_ALLOWED);
    }
    for (uint32_t idx = 0; idx < site->never_count; idx++) {
        core_str_t never = {site->never[idx].text, site->never[idx].len};
        desksite_fuzz_require(desksite_judge_path(site, never) == DESKSITE_PATH_NEVER);
    }
    for (uint32_t idx = 0; idx < site->refused_count; idx++) {
        core_str_t host = {site->refused[idx].name, site->refused[idx].len};
        desksite_fuzz_require(!desksite_lists_host(site, host));
    }
}

static void desksite_fuzz_site(core_str_t input) {
    desksite_error_t err = {DESKSITE_OK, 0};
    desksite_finding_t finding = {DESKSITE_OK, 0};
    desksite_rc status = desksite_parse(input, &fuzz_site, &err);
    desksite_fuzz_require(err.reason == status);
    if (status != DESKSITE_OK) {
        desksite_fuzz_require(fuzz_site.format_ver == 0 && fuzz_site.path_count == 0);
        return;
    }
    desksite_fuzz_paths(&fuzz_site);
    desksite_fuzz_require(desksite_parse(input, &fuzz_again, &err) == DESKSITE_OK);
    desksite_fuzz_require(memcmp(&fuzz_site, &fuzz_again, sizeof fuzz_site) == 0);
    status = desksite_check_plan(&fuzz_site, &fuzz_plan, &finding);
    desksite_fuzz_require(finding.reason == status);
}

static void desksite_fuzz_prepare(void) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    desksite_error_t site_err = {DESKSITE_OK, 0};
    desksite_fuzz_require(deskplan_parse(core_str_from_cstr(desksite_plan_text), &fuzz_plan, &err) == DESKPLAN_OK);
    desksite_fuzz_site(desksite_fixture_example());
    desksite_fuzz_require(desksite_parse(desksite_fixture_example(), &fuzz_site, &site_err) == DESKSITE_OK);
    fuzz_ready = true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    desksite_error_t err = {DESKSITE_OK, 0};
    core_str_t input = {(const char *)data, size};
    if (!fuzz_ready) {
        desksite_fuzz_prepare();
    }
    desksite_fuzz_site(input);
    desksite_fuzz_require(desksite_parse(desksite_fixture_example(), &fuzz_site, &err) == DESKSITE_OK);
    desksite_path_verdict verdict = desksite_judge_path(&fuzz_site, input);
    bool same = core_str_eq(input, core_str_from_cstr("/new"));
    desksite_fuzz_require(!same || verdict == DESKSITE_PATH_ALLOWED);
    return 0;
}
