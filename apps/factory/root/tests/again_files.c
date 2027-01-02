#include "apps/factory/root/tests/again_files.h"

#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_said.h"
#include "apps/factory/leaks/leaks_scan.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { SETTINGS_BYTES = 2048, BASE_MOST = 72 };

static const char LOGIN[] = "{\"refresh_token\":\"1//0made-up-for-this-test\"}\n";
static const char MODEL_KEY[] = "made-up-model-key-for-this-test\n";

char again_scan_file[AGAIN_PATH_BYTES];
static char folder[AGAIN_PATH_BYTES];
static char inner[AGAIN_PATH_BYTES];
static char login_file[AGAIN_PATH_BYTES];
static char key_file[AGAIN_PATH_BYTES];
static char said_file[AGAIN_PATH_BYTES];
static char rules_file[AGAIN_PATH_BYTES];
static char settings[SETTINGS_BYTES];

static bool file_made(const char *path, const void *bytes, size_t len) {
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    bool written;
    if (descriptor < 0) return false;
    written = write(descriptor, bytes, len) == (ssize_t)len;
    (void)close(descriptor);
    return written;
}

static void name_files(void) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || strlen(base) > BASE_MOST) base = "/tmp";
    (void)snprintf(folder, sizeof folder, "%s/factory-again-%lld", base, (long long)getpid());
    (void)snprintf(inner, sizeof inner, "%s/antigravity-cli", folder);
    (void)snprintf(login_file, sizeof login_file, "%s/antigravity-oauth-token-unified", inner);
    (void)snprintf(key_file, sizeof key_file, "%s/model.key", folder);
    (void)snprintf(again_scan_file, sizeof again_scan_file, "%s/factory-scan", folder);
    (void)snprintf(said_file, sizeof said_file, "%s/factory-said", folder);
    (void)snprintf(rules_file, sizeof rules_file, "%s/leaks.toml", folder);
}

bool again_files_make(void) {
    name_files();
    if (mkdir(folder, 0700) != 0 || mkdir(inner, 0700) != 0) return false;
    if (!file_made(login_file, LOGIN, sizeof LOGIN - 1u) || !file_made(key_file, MODEL_KEY, sizeof MODEL_KEY - 1u)) return false;
    return file_made(again_scan_file, factory_leaks_scan, factory_leaks_scan_len) &&
           file_made(said_file, factory_leaks_said, factory_leaks_said_len) &&
           file_made(rules_file, factory_leaks_rules, factory_leaks_rules_len);
}

void again_files_remove(void) {
    (void)unlink(login_file);
    (void)unlink(key_file);
    (void)unlink(again_scan_file);
    (void)unlink(said_file);
    (void)unlink(rules_file);
    (void)rmdir(inner);
    (void)rmdir(folder);
}

static void setting(core_buf_t *text, const char *name, const char *value) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr("="));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\n"));
}

const char *again_files_settings(const char *credentials, uint8_t engine) {
    core_buf_t text;
    if (!core_buf_init(&text, settings, sizeof settings)) return NULL;
    core_buf_put_str(&text, core_str_from_cstr(credentials));
    setting(&text, "FACTORY_AGENT_IMAGE", "agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    setting(&text, "FACTORY_SCAN_FILE", again_scan_file);
    setting(&text, "FACTORY_ENGINE", engine == AGAIN_AGY ? "agy" : "opencode");
    if (engine == AGAIN_AGY) {
        setting(&text, "FACTORY_AGY_OUT_DIR", "/srv/factory/out/box");
        setting(&text, "FACTORY_AGY_LOGIN_DIR", folder);
    } else {
        setting(&text, "FACTORY_MODEL_KEY_FILE", key_file);
        setting(&text, "FACTORY_OPENCODE_OUT_DIR", "/srv/factory/out");
        setting(&text, "FACTORY_RUNS_AT_ONCE", "2");
    }
    return core_buf_overflow(&text) ? NULL : core_buf_cstr(&text);
}
