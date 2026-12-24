#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/lake/command/kind/tests/kind_kit.h"

typedef struct kind_case {
    const char *command;
    const char *kind;
} kind_case;

static void check_cases(ctest_t *test, const kind_case *cases, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) CHECK_EQ_STR(test, kind_of(cases[index].command), cases[index].kind);
}

static void t_simple_commands_and_lists(ctest_t *test) {
    static const kind_case cases[] = {
        {"make", "make"},
        {"", "?"},
        {"cd /work/tree", "?"},
        {"cd /work && buck2 build //a:b 2>&1 | tail -5; python3 count.py", "buck2 build+count.py"},
        {"make; ninja; meson", "make+ninja"},
        {"make && make", "make"},
        {"git status; git log; git status", "git status+git log"},
        {"make&ninja", "make+ninja"},
        {"make || ninja\nmeson", "make+ninja"},
        {"(cd a; make) | tee log", "make"},
        {"{ make; } > log", "make"},
        {"make # ; ninja", "make"},
        {"make a#b; ninja", "make+ninja"},
        {"timeout 5 \\\n  make \\\n  all", "make"},
        {"ma\\\nke; git sta\\\ntus", "make+git status"},
        {"\\make\r", "make"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_only_the_file_name_of_a_program_counts(ctest_t *test) {
    static const kind_case cases[] = {
        {"/opt/tools/bin/buck2 test //...", "buck2 test"},
        {"$HOME/bin/meter --all", "meter"},
        {"\"$HOME\"/bin/meter", "meter"},
        {"\"${ROOT:-/a}/meter\" x", "meter"},
        {"\"$(dirname \"$0\")/meter\" x", "meter"},
        {"'/a/meter' x", "meter"},
        {"$TOOL build", "?"},
        {"\"${ARGS[@]}\"", "?"},
        {"/a/b/", "?"},
        {"\"/a b/meter\"", "?"},
        {"-x", "?"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_light_programs_count_only_alone(ctest_t *test) {
    static const kind_case cases[] = {
        {"cat a | grep b | wc -l", "cat+grep"},
        {"cat a | sqlite3 b", "sqlite3"},
        {"ls; make", "make"},
        {"sleep 30", "sleep"},
        {"sleep 30; cat a", "sleep+cat"},
        {"[ -f a ] && cat a", "cat"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_redirections_are_no_programs(ctest_t *test) {
    static const kind_case cases[] = {
        {"make 2>&1", "make"},
        {">log make", "make"},
        {"2> log make >> more", "make"},
        {"make &> log", "make"},
        {"make &>> log; ninja >& log", "make+ninja"},
        {"git 2>/dev/null log", "git log"},
        {"wasm-opt <<< \"a; b\"", "wasm-opt"},
        {"make 3<&- >| log | ninja |& meson", "make+ninja"},
        {"exec {lock}>/a/lock; buck2 build; python3 y.py", "buck2 build+y.py"},
        {"exec {lock}>/a/lock; flock \"$lock\"; make", "make"},
        {"exec {lock_2}<> /a/lock {COPROC[1]}>&-; make", "make"},
        {"{a,b}>log; make", "?+make"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_assignments_are_passed_over(ctest_t *test) {
    static const kind_case cases[] = {
        {"MODE=fast make", "make"},
        {"A=1 B='x y' C=\"$D\" E+=2 make", "make"},
        {"A=1", "?"},
        {"list=(a 'b)' \"c\" $(meter)); make", "meter+make"},
        {"list[1]=a make", "make"},
        {"seen[${x}]=1; buck2 build; python3 y.py", "buck2 build+y.py"},
        {"seen[\"$x y]\"]=1; seen['a b']+=1; buck2 build; python3 y.py", "buck2 build+y.py"},
        {"a[${#a[@]}]=x; make", "make"},
        {"counts[$((i+1))]=1; make", "make"},
        {"a[b[1] + (2)]=(x y) make", "make"},
        {"if true; then seen[$(git log)]=1; fi; make", "git log+make"},
        {"a[x y] b; make", "?+make"},
        {"a[x y; make", "?"},
        {"x=$(git log)", "git log"},
        {"x=$(git log -1) make", "git log+make"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_standard_wrappers_are_passed_over(ctest_t *test) {
    static const kind_case cases[] = {
        {"timeout -k 5 --signal=KILL 60 make", "make"},
        {"timeout --kill-after 5 60 make", "make"},
        {"env -u HOME -i A=1 \"B=/x/y\" make", "make"},
        {"nice -n 10 ionice -c3 make", "make"},
        {"nice -19 make", "make"},
        {"nohup setsid -f make &", "make"},
        {"time -p make", "make"},
        {"sudo -u other -- make", "make"},
        {"find . -name a | xargs -0 -n 1 -I {} meter {}", "meter"},
        {"flock -w 5 /a/lock make", "make"},
        {"timeout 5 bash -c 'make'", "make"},
        {"command -v ninja", "?"},
        {"timeout --unknown 5 make", "?"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_wrapper_named_by_the_caller_is_passed_over(ctest_t *test) {
    static const kind_case cases[] = {
        {"lane.sh make", "make"},
        {"LANE=a SHORT=1 /a/b/lane.sh --quick -n --room=3 make", "make"},
        {"LANE=a lane.sh B=1 queue timeout 5 git log", "git log"},
        {"bash /a/lane.sh -q python3 count.py", "count.py"},
        {"lane.sh bash -c 'make; ninja'", "make+ninja"},
        {"other.sh make", "other.sh"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_an_interpreter_with_a_file_is_the_file(ctest_t *test) {
    static const kind_case cases[] = {
        {"bash x.sh", "x.sh"},
        {"bash -eu -o pipefail /a/x.sh b", "x.sh"},
        {"bash +x x.sh", "x.sh"},
        {"python3 -u y.py", "y.py"},
        {"python3.12 -W ignore -I y.py", "y.py"},
        {"/a/venv/bin/python y.py", "y.py"},
        {"python3 -c 'import a; b'", "python3"},
        {"python3 -m unittest a.b", "python3"},
        {"python3 - <<END\nimport a\nEND", "python3"},
        {"python3 < y.py", "python3"},
        {"perl -pe 's/a/b/' c", "perl"},
        {"node --require a.js b.js", "b.js"},
        {"node --unheard-of a b.js", "node"},
        {"bash", "bash"},
        {"bash -s word", "bash"},
        {"bash \"$SCRIPT\"", "?"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_programs_of_the_table_get_their_next_word(ctest_t *test) {
    static const kind_case cases[] = {
        {"git -C /a/b -c user.name=c --no-pager log --oneline", "git log"},
        {"git --git-dir /a/b status", "git status"},
        {"gh -R owner/name pr view 1", "gh pr"},
        {"docker --context far run --rm image make", "docker run"},
        {"buck2 --isolation-dir other build //a", "buck2 build"},
        {"cargo +nightly test", "cargo test"},
        {"git", "git"},
        {"git --version; make", "git+make"},
        {"git --unheard-of value log", "git"},
        {"git \"$WORD\"", "git ?"},
        {"git a/b", "git ?"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_substitution_is_read(ctest_t *test) {
    static const kind_case cases[] = {
        {"echo $(git log)", "git log"},
        {"echo \"$(gh pr view 1)\"", "gh pr"},
        {"echo \"a $(echo \"b; ninja\" | meter) c; d\"", "meter"},
        {"echo \"${A:-$(meter)}\"", "meter"},
        {"echo $((1 + 2)) $((a << 3)); make", "make"},
        {"diff <(meter a) <(git show b)", "meter+git show"},
        {"echo '$(meter)'", "echo"},
        {"echo \"\\$(meter)\"", "echo"},
        {"echo `meter`", "echo"},
        {"x=$(case a in b) meter;; esac); make", "meter+make"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_text_of_a_shell_is_read_one_level_deep(ctest_t *test) {
    static const kind_case cases[] = {
        {"bash -c 'make a; ninja b'", "make+ninja"},
        {"sh -c \"make \\\"a; meson\\\"; ninja\"", "make+ninja"},
        {"bash -lc 'make'", "make"},
        {"bash -co pipefail 'cat /a/b | make'", "make"},
        {"bash -c -e make", "make"},
        {"bash -c $'make\\nninja'", "make+ninja"},
        {"bash -c 'bash -c \"make\"'", "bash"},
        {"bash -c 'bash -c \"make\"; ninja'; meson", "bash+ninja"},
        {"bash -c \"x $(bash -c 'make')\"", "bash+x"},
        {"bash -c 'cat <<E\nmake\nE\nninja' word; meson", "ninja+meson"},
        {"bash -c", "bash"},
        {"bash -c 'x.sh", "bash"},
        {"ssh far 'make'", "ssh"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_program_after_a_here_document_is_found(ctest_t *test) {
    static const kind_case cases[] = {
        {"cat > a <<END\nmeter it's\nEND\nmake", "make"},
        {"cat <<'END' > a\nmeter\nEND \nEND\nmake", "make"},
        {"cat <<-\"E D\"\n\tmeter\n\tE D\nmake", "make"},
        {"cat <<A <<B\nB\nA\nA\nB\nmake", "make"},
        {"git commit -m \"$(cat <<'END'\nmeter (a\nEND\n)\" && make", "git commit+make"},
        {"cat <<END\nmeter\n$(ninja)", "cat"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_shell_words_are_no_programs(ctest_t *test) {
    static const kind_case cases[] = {
        {"if ! test -f a; then make; else ninja; fi", "make+ninja"},
        {"for name in meter b; do make $name; done", "make"},
        {"for ((i = 0; i < 3; i++)); do make; done", "make"},
        {"case $a in b|c) make;; (d) ninja ;; esac; meson", "make+ninja"},
        {"case $a in\n  b)\n    ls ;;\nesac\nmeson", "meson"},
        {"build() { make; }; ninja", "make+ninja"},
        {"function build { make; }", "make"},
        {"[[ $a =~ (meter|b) && b < c ]] && make", "make"},
        {"[[ -f a &&\n b ]] || make", "make"},
        {"((count++)); make", "make"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_waiting_loop_is_marked(ctest_t *test) {
    static const kind_case cases[] = {
        {"until grep -q a b; do sleep 5; done; tail b", "sleep:grep+tail"},
        {"while true; do sleep 5; done", "sleep:sleep"},
        {"while ! gh pr checks 1; do sleep 60; done", "sleep:gh pr"},
        {"for a in b; do make; done; sleep 5", "make"},
        {"while :; do bash -c 'sleep 5'; done", "sleep:sleep"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_an_odd_word_is_a_question_mark(ctest_t *test) {
    static const kind_case cases[] = {
        {"abcdefghijklmnopqrstuvwx", "abcdefghijklmnopqrstuvwx"},
        {"abcdefghijklmnopqrstuvwxy", "?"},
        {"job12345", "job12345"},
        {"job123456", "?"},
        {"git job123456", "git ?"},
        {"b\xc3\xa4r", "?"},
        {"a:b; make", "?+make"},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

CTEST_SUITE("command_kind", {"simple_commands_and_lists", t_simple_commands_and_lists},
            {"only_the_file_name_of_a_program_counts", t_only_the_file_name_of_a_program_counts},
            {"light_programs_count_only_alone", t_light_programs_count_only_alone},
            {"redirections_are_no_programs", t_redirections_are_no_programs},
            {"assignments_are_passed_over", t_assignments_are_passed_over},
            {"standard_wrappers_are_passed_over", t_standard_wrappers_are_passed_over},
            {"a_wrapper_named_by_the_caller_is_passed_over", t_a_wrapper_named_by_the_caller_is_passed_over},
            {"an_interpreter_with_a_file_is_the_file", t_an_interpreter_with_a_file_is_the_file},
            {"programs_of_the_table_get_their_next_word", t_programs_of_the_table_get_their_next_word},
            {"a_substitution_is_read", t_a_substitution_is_read},
            {"the_text_of_a_shell_is_read_one_level_deep", t_the_text_of_a_shell_is_read_one_level_deep},
            {"a_program_after_a_here_document_is_found", t_a_program_after_a_here_document_is_found},
            {"shell_words_are_no_programs", t_shell_words_are_no_programs},
            {"a_waiting_loop_is_marked", t_a_waiting_loop_is_marked},
            {"an_odd_word_is_a_question_mark", t_an_odd_word_is_a_question_mark})
