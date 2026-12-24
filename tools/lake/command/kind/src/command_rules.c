#include "tools/lake/command/kind/src/command_rules.h"

#include <stddef.h>
#include <string.h>

const command_rule command_rule_given = {.names = "", .role = COMMAND_GIVEN};

static const command_rule command_rules[] = {
    {.names = "cd pushd popd dirs test true false exit return break continue set shopt export unset local declare typeset "
              "readonly alias unalias shift trap wait read eval source . ulimit umask hash jobs disown bg fg let getopts "
              "mapfile readarray history",
     .role = COMMAND_SILENT},
    {.names = "grep egrep fgrep zgrep rg cat zcat tac sed awk gawk head tail less more ls find wc sort uniq cut tr echo printf "
              "tee date stat file basename dirname readlink realpath which type diff cmp comm mkdir rmdir touch rm cp mv ln "
              "chmod chown pwd ps pgrep pkill kill sleep jq column paste seq df du free id whoami uname hostname md5sum "
              "sha256sum nl rev fold od xxd hexdump strings expr bc mktemp printenv",
     .role = COMMAND_LIGHT},
    {.names = "timeout", .role = COMMAND_WRAPPER, .operands = 1, .flags = "v", .values = "ks",
     .long_flags = "--foreground --preserve-status --verbose", .long_values = "--kill-after --signal"},
    {.names = "env", .role = COMMAND_WRAPPER, .flags = "i0v", .values = "uC", .long_flags = "--ignore-environment --null --debug",
     .long_values = "--unset --chdir"},
    {.names = "nice", .role = COMMAND_WRAPPER, .flags = "0123456789", .values = "n", .long_values = "--adjustment"},
    {.names = "ionice", .role = COMMAND_WRAPPER, .flags = "t0123456789", .values = "cn", .long_flags = "--ignore",
     .long_values = "--class --classdata"},
    {.names = "nohup builtin command chronic unbuffer", .role = COMMAND_WRAPPER, .flags = "p"},
    {.names = "exec", .role = COMMAND_WRAPPER, .flags = "cl", .values = "a"},
    {.names = "setsid", .role = COMMAND_WRAPPER, .flags = "cfw", .long_flags = "--ctty --fork --wait"},
    {.names = "time", .role = COMMAND_WRAPPER, .flags = "pvaq", .values = "fo", .long_flags = "--portability --verbose --append --quiet",
     .long_values = "--format --output"},
    {.names = "stdbuf", .role = COMMAND_WRAPPER, .values = "ioe", .long_values = "--input --output --error"},
    {.names = "sudo doas", .role = COMMAND_WRAPPER, .flags = "AbEHknPSi", .values = "ugpCDhRrtTU",
     .long_flags = "--non-interactive --preserve-env --login --set-home --stdin --background",
     .long_values = "--user --group --prompt --chdir --host"},
    {.names = "xargs", .role = COMMAND_WRAPPER, .flags = "0rtpxo", .values = "aEILnPsd",
     .long_flags = "--null --no-run-if-empty --verbose --interactive --exit --open-tty",
     .long_values = "--arg-file --delimiter --max-args --max-procs --max-lines --max-chars"},
    {.names = "flock", .role = COMMAND_WRAPPER, .operands = 1, .flags = "sxeunoF", .values = "wE",
     .long_flags = "--shared --exclusive --unlock --nonblock --nb --close --no-fork --verbose",
     .long_values = "--timeout --wait --conflict-exit-code"},
    {.names = "taskset", .role = COMMAND_WRAPPER, .operands = 1, .flags = "c", .long_flags = "--cpu-list"},
    {.names = "chrt", .role = COMMAND_WRAPPER, .operands = 1, .flags = "bfiorv", .values = "TPD",
     .long_flags = "--batch --fifo --idle --other --rr --verbose"},
    {.names = "watch", .role = COMMAND_WRAPPER, .flags = "bcdegtx", .values = "n",
     .long_flags = "--beep --color --differences --errexit --chgexit --no-title --exec", .long_values = "--interval"},
    {.names = "systemd-run", .role = COMMAND_WRAPPER, .flags = "GPdqtrS", .values = "puEMH",
     .long_flags = "--user --system --scope --wait --pipe --pty --quiet --collect --same-dir --no-block --no-ask-password",
     .long_values = "--property --unit --slice --setenv --working-directory --uid --gid --description --nice --service-type"},
    {.names = "bash sh dash zsh ksh", .role = COMMAND_SHELL, .flags = "abefhiklmnprtuvxBCEHPTD", .values = "oO",
     .long_flags = "--norc --noprofile --login --posix --verbose --restricted", .long_values = "--rcfile --init-file"},
    {.names = "python python2 python3", .role = COMMAND_INTERPRETER, .flags = "bBdEiIOPqsSuvx", .values = "WX",
     .long_values = "--check-hash-based-pycs"},
    {.names = "perl", .role = COMMAND_INTERPRETER, .flags = "acfgilnpsStTuUwWX0", .values = "I"},
    {.names = "ruby", .role = COMMAND_INTERPRETER, .flags = "adlnpsSwW", .values = "IrC"},
    {.names = "node nodejs", .role = COMMAND_INTERPRETER, .values = "rC",
     .long_flags = "--test --watch --inspect --inspect-brk --no-warnings --expose-gc --enable-source-maps --trace-warnings "
                   "--experimental-strip-types",
     .long_values = "--require --import --loader --env-file --conditions"},
    {.names = "git", .role = COMMAND_WITH_WORD, .flags = "pP", .values = "Cc",
     .long_flags = "--no-pager --paginate --bare --no-replace-objects --literal-pathspecs --no-optional-locks",
     .long_values = "--git-dir --work-tree --namespace --super-prefix --config-env"},
    {.names = "gh", .role = COMMAND_WITH_WORD, .values = "R", .long_values = "--repo --hostname"},
    {.names = "docker podman nerdctl", .role = COMMAND_WITH_WORD, .flags = "Dr", .values = "Hcl", .long_flags = "--debug --tls --tlsverify --remote",
     .long_values = "--host --context --log-level --config --tlscacert --tlscert --tlskey --root --runroot --connection --url"},
    {.names = "buck2 bazel bazelisk", .role = COMMAND_WITH_WORD, .values = "v", .long_flags = "--batch --nohome_rc --nosystem_rc",
     .long_values = "--isolation-dir --verbose --client-metadata --output_base --output_user_root --bazelrc"},
    {.names = "cargo rustup", .role = COMMAND_WITH_WORD, .flags = "vq", .values = "CZ",
     .long_flags = "--locked --offline --frozen --verbose --quiet", .long_values = "--config --color"},
    {.names = "npm pnpm yarn bun deno", .role = COMMAND_WITH_WORD, .flags = "sgy", .values = "wCF",
     .long_flags = "--silent --global --yes --bun --recursive", .long_values = "--prefix --workspace --registry --loglevel --dir --filter --cwd"},
    {.names = "npx bunx uvx", .role = COMMAND_WITH_WORD, .flags = "yq", .values = "p",
     .long_flags = "--yes --no --no-install --quiet --bun --offline", .long_values = "--package --from --with --python"},
    {.names = "uv", .role = COMMAND_WITH_WORD, .flags = "qvn", .long_flags = "--quiet --verbose --offline --no-cache --no-progress --no-config",
     .long_values = "--directory --project --python --color --cache-dir --config-file"},
    {.names = "pip pip3", .role = COMMAND_WITH_WORD, .flags = "qv", .long_flags = "--quiet --verbose --isolated --disable-pip-version-check",
     .long_values = "--python --proxy --log --cache-dir --timeout --retries"},
    {.names = "systemctl", .role = COMMAND_WITH_WORD, .flags = "alqfr", .values = "HMtpnosP",
     .long_flags = "--user --system --global --no-pager --quiet --now --force --all --full --failed --no-block --no-legend --plain",
     .long_values = "--host --machine --type --property --state --output --lines --signal --job-mode --root"},
    {.names = "kubectl helm", .role = COMMAND_WITH_WORD, .values = "nsv",
     .long_values = "--namespace --context --kubeconfig --cluster --user --server --token --kube-context"},
    {.names = "go", .role = COMMAND_WITH_WORD, .values = "C"},
    {.names = "apt apt-get", .role = COMMAND_WITH_WORD, .flags = "yqsdf", .values = "oct",
     .long_flags = "--yes --quiet --assume-yes --no-install-recommends", .long_values = "--option --config-file --target-release"},
    {.names = "flutter dart", .role = COMMAND_WITH_WORD, .flags = "v", .values = "d",
     .long_flags = "--verbose --no-version-check --suppress-analytics --disable-analytics", .long_values = "--device-id --packages"},
    {.names = "brew snap terraform wrangler", .role = COMMAND_WITH_WORD, .values = "c", .long_values = "--config --cwd --env"},
};

bool command_listed(const char *list, core_str_t word) {
    core_str_t rest = core_str_from_cstr(list);
    core_str_t item;
    const core_str_t space = {" ", 1};
    while (rest.len > 0) {
        (void)core_str_split_once(rest, space, &item, &rest);
        if (core_str_eq(item, word)) return true;
    }
    return false;
}

const command_rule *command_rule_find(core_str_t name) {
    const core_str_t versioned = {"python3.", 8};
    size_t index;
    if (core_str_starts_with(name, versioned)) name.len = 7;
    for (index = 0; index < sizeof command_rules / sizeof command_rules[0]; index++) {
        if (command_listed(command_rules[index].names, name)) return &command_rules[index];
    }
    return NULL;
}

static uint32_t long_option(const command_rule *rule, core_str_t word) {
    if (memchr(word.ptr, '=', word.len) != NULL || word.len == 2) return 0;
    if (command_listed(rule->long_values, word)) return COMMAND_OPTION_VALUE;
    return command_listed(rule->long_flags, word) ? 0 : COMMAND_OPTION_STOP;
}

static bool has_letter(const char *letters, char letter) {
    return letters != NULL && letter != '\0' && strchr(letters, letter) != NULL;
}

uint32_t command_rule_option(const command_rule *rule, core_str_t word) {
    uint32_t found = 0;
    size_t index;
    if (rule->role == COMMAND_GIVEN) return 0;
    if (word.len > 1 && word.ptr[1] == '-') return long_option(rule, word);
    for (index = 1; index < word.len; index++) {
        if (has_letter(rule->values, word.ptr[index])) {
            return index + 1 == word.len ? found | COMMAND_OPTION_VALUE : found;
        }
        if (rule->role == COMMAND_SHELL && word.ptr[index] == 'c') {
            found = COMMAND_OPTION_TEXT;
        } else if (!has_letter(rule->flags, word.ptr[index])) {
            return COMMAND_OPTION_STOP;
        }
    }
    return found;
}
