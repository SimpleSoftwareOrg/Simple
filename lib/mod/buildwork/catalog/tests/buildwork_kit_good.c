#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

static buildwork_kit_record changed;

const char *const buildwork_kit_good[BUILDWORK_KIT_GOOD] = {
    [BUILDWORK_KIT_ASK_EDIT] = "1200 asked key=d:k tree=d:t question=d:q required=d:f workspace=1010 edit=1 version=900 against=900 work=n:w project=1 "
                               "question_bytes=633 kind=1 use=1 modes=3 part=1 parts=1 why=1 try=1 changed=3 targets=2",
    [BUILDWORK_KIT_ASK_PARENTS] = "1200 asked key=d:k tree=d:t question=d:q required=d:f workspace=1010 edit=1 version=900 against=900 work=n:w project=1 "
                                  "question_bytes=634 kind=2 use=1 modes=3 part=1 parts=1 why=2 try=1 targets=2",
    [BUILDWORK_KIT_ASK_LATEST] = "1200 asked key=d:k tree=d:t question=d:q required=d:f workspace=1010 edit=1 version=950 against=950 work=n:w project=1 "
                                 "question_bytes=633 kind=1 use=1 modes=3 part=1 parts=1 why=3 try=1 targets=2",
    [BUILDWORK_KIT_ASK_DONE] = "1200 asked key=d:k tree=d:t question=d:q required=d:f workspace=1010 edit=1 version=950 against=950 work=n:w project=1 "
                               "question_bytes=634 kind=2 use=2 modes=3 part=1 parts=1 why=4 try=1 targets=2",
    [BUILDWORK_KIT_ASK_BEFORE] = "1330 asked key=d:k tree=d:v question=d:q required=d:f version=900 serves=1200 work=n:w project=1 question_bytes=633 "
                                 "kind=1 use=1 modes=3 part=1 parts=1 why=5 try=1 targets=2",
    [BUILDWORK_KIT_ASK_PROOF] = "1600 asked key=d:k tree=d:c question=d:q required=d:f workspace=1010 edit=1 version=900 against=900 serves=1500 "
                                "work=n:w project=1 question_bytes=640 kind=1 use=1 modes=3 part=1 parts=1 why=6 try=1 targets=4",
    [BUILDWORK_KIT_ASK_LANDING] = "2000 asked key=d:k tree=d:t question=d:q required=d:n asker=d:land version=900 against=800 answer_to=4294967310 "
                                  "work=n:w project=1 question_bytes=640 kind=3 use=2 modes=7 part=1 parts=1 why=7 try=1",
    [BUILDWORK_KIT_ASK_SINGLE] = "2000 asked key=d:k tree=d:t question=d:q required=d:f asker=d:land version=900 against=800 answer_to=4294967310 "
                                 "work=n:w project=1 question_bytes=640 kind=1 use=1 modes=2 part=1 parts=1 why=7 try=1 fresh=1 targets=1 not_machines=4",
    [BUILDWORK_KIT_ASK_NIGHT] = "3000 asked key=d:k tree=d:v question=d:q required=d:e version=900 work=n:w project=1 day=20811 question_bytes=640 "
                                "kind=3 use=1 modes=7 part=1 parts=1 why=8 try=1 fresh=1",
    [BUILDWORK_KIT_ASK_DIFFERS] = "3100 asked key=d:k tree=d:v question=d:q required=d:f version=900 serves=3000 work=n:w project=1 day=20811 "
                                  "question_bytes=660 kind=1 use=1 modes=7 part=1 parts=1 why=9 try=1 fresh=1 targets=3 not_machines=4",
    [BUILDWORK_KIT_ASK_PERSON] = "3200 asked key=d:k tree=d:v question=d:q required=d:e version=900 answer_to=4294967314 work=n:w project=1 person=7 "
                                 "question_bytes=640 kind=3 use=1 modes=7 part=1 parts=1 why=10 try=1",
    [BUILDWORK_KIT_ASK_LIST] = "1740 asked key=d:k tree=d:t question=d:q workspace=1010 edit=1 version=950 against=950 serves=1730 work=n:w project=1 "
                               "question_bytes=636 kind=4 use=1 modes=3 part=1 parts=1 why=4 try=1 helps=1",
    [BUILDWORK_KIT_ASK_PART] = "1770 asked key=d:k tree=d:t question=d:q required=d:n workspace=1010 edit=1 version=950 against=950 serves=1730 "
                               "work=n:w project=1 question_bytes=1300 kind=2 use=2 modes=3 part=1 parts=2 why=4 try=1 helps=2 targets=34",
    [BUILDWORK_KIT_GREEN] = "1810 answered key=d:k answer=d:a details=d:l engine=d:e image=d:i asked=1770 work=n:w required=34 covered=34 ran=30 stored=4 "
                            "touched=2 waited_ms=800 ended_ms=81000 project=1 checks=12 verdict=1 level=2 engine_class=2 made=1 kind=2 use=2 tries=1 "
                            "machine=2 why=4 |",
    [BUILDWORK_KIT_RED] = "1300 answered key=d:k answer=d:a details=d:l engine=d:e image=d:i asked=1200 work=n:w required=4 covered=4 red=3 ran=4 touched=2 "
                          "waited_ms=300 first_red_ms=1200 ended_ms=1700 project=1 reds=3 verdict=2 level=2 engine_class=1 made=1 kind=1 use=1 tries=1 "
                          "machine=2 why=1 | x_test/1/2/2 , x_test/4/1/2 , structure/5/0/2",
    [BUILDWORK_KIT_NOT_PROVEN] = "4360 answered key=d:k answer=d:a details=d:l engine=d:e image=d:i asked=4330 work=n:w required=2 ended_ms=12 project=1 "
                                 "verdict=3 reason=8 level=2 engine_class=1 made=1 kind=1 use=1 tries=1 why=1 |",
    [BUILDWORK_KIT_FAULT] = "3300 answered key=d:k answer=d:a details=d:l engine=d:e image=d:i asked=3200 work=n:w waited_ms=9000 ended_ms=60000 project=1 "
                            "verdict=4 level=2 engine_class=1 made=1 fault=1 kind=1 use=1 tries=3 why=1 |",
    [BUILDWORK_KIT_REPEAT] = "2440 answered key=d:k answer=d:a details=d:l engine=d:e image=d:i asked=2430 repeats=2300 work=n:w required=2 covered=2 red=1 "
                             "stored=2 touched=1 waited_ms=4294967295 project=1 reds=1 verdict=2 level=2 engine_class=1 made=2 kind=1 use=1 why=1 | "
                             "y_test/4/3",
    [BUILDWORK_KIT_JOINED] = "1820 answered key=d:k engine=d:e image=d:i asked=1730 work=n:w required=66 covered=66 ran=66 touched=2 waited_ms=2900 "
                             "ended_ms=81000 project=1 checks=12 verdict=1 level=2 engine_class=2 made=3 kind=2 use=2 why=4 |",
    [BUILDWORK_KIT_NOBODY] = "8025 answered key=d:k engine=d:e image=d:i asked=8002 work=n:w waited_ms=4294967295 project=1 verdict=4 made=4 fault=4 kind=4 "
                             "use=1 fresh=1 tries=3 why=8 |",
    [BUILDWORK_KIT_JOIN] = "2220 joined asked=2210 with=2200 waiting=2",
    [BUILDWORK_KIT_CANCEL] = "2260 cancelled asked=2200 edit=2 why=1",
    [BUILDWORK_KIT_TOLD] = "1310 told workspace=1010 call=1100 about=1300 edit=1 what=1 said=2",
    [BUILDWORK_KIT_DOUBT] = "7290 withdrawn first=1 last=7289 witness=7220 night=7200 engine=d:e image=d:i project=1 why=1 running=1",
    [BUILDWORK_KIT_PROOFS] = "6010 proof_asked list=d:p tree=d:t workspace=5010 edit=1 version=1700 call=6000 project=1 rows=2 | "
                             "d:c/p1/x_test/1 , 0/p2/x_test/3",
    [BUILDWORK_KIT_PROVEN] = "6110 proof_answered proof=6010 answer=6060 before=6100 test=n:x_test row=1 outcome=1",
    [BUILDWORK_KIT_SAME] = "8232 night_judged asked=8200 answer=8230 compared=7390 version=7000 day=20816 project=1 result=1",
    [BUILDWORK_KIT_DIFFERS] = "7289 night_judged asked=7200 answer=7220 compared=7100 version=7000 details=d:d day=20812 project=1 differs=1 result=2 "
                              "repeats=3",
    [BUILDWORK_KIT_NOT_DONE] = "8050 night_judged version=7000 day=20814 project=1 result=4 missed=2",
    [BUILDWORK_KIT_NOTHING] = "6630 night_judged asked=6500 answer=6600 version=5500 day=20811 project=1 result=5",
    [BUILDWORK_KIT_RETURNED] = "3298 returned answer=d:a details=d:l asked=3200 own=3270",
    [BUILDWORK_KIT_TAKEN] = "7256 list_taken list=d:n asked=7200 answered=7220 what=2 round=2",
};

bool buildwork_kit_is_sound_with(const char *line, const char *changes) {
    if (!buildwork_kit_read(core_str_from_cstr(line), &changed) || !buildwork_kit_change(&changed, changes)) return false;
    return buildwork_kit_is_sound(&changed);
}
