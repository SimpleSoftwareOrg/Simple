#include <string.h>

#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/harm_kit.h"
#include "apps/demo/host/tests/life.h"
#include "ctest/ctest.h"

enum { SHARES = 360, STEPS_LEAST = 40, RANDOM_KILLS = 4, RANDOM_CALLS = 1500, READING_CALLS = 60, RANDOM_ANSWERS = 40 };

static life_answer answer;

static void check_steps(ctest_t *test, uint32_t first) {
    const steps_order order = {.after_exchange = HARM_AFTER_EXCHANGE, .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = STEPS_LEAST}), "right");
}

static void t_a_kill_at_a_random_call(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.harm_at = harm_drawn(seed, RANDOM_CALLS), .after_exchange = HARM_AFTER_EXCHANGE, .every_call = true};
        CHECK_EQ_STR(test, harm_at(order, &steps), "right");
    }
}

static void t_a_kill_while_the_file_is_read(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.harm_at = harm_drawn(seed, READING_CALLS), .after_exchange = HARM_AFTER_EXCHANGE,
                             .files_before = HARM_FILES_BEFORE, .every_call = true};
        CHECK_EQ_STR(test, harm_at(order, &steps), "right");
    }
}

static void check_a_kill(ctest_t *test, bool is_exchanged, uint32_t answers) {
    CHECK(test, harm_lay_more() && life_restore() && life_start() && harm_client_begins());
    if (is_exchanged) CHECK(test, life_said("exchanged; requests waited"));
    CHECK(test, harm_client_answers(answers));
    life_kill();
    CHECK(test, harm_client_ends());
    CHECK_EQ_STR(test, harm_holds(true) ? "right" : harm_problem(), "right");
}

static void t_a_kill_before_an_answer(ctest_t *test) {
    check_a_kill(test, false, 0);
}

static void t_a_kill_after_a_random_answer(ctest_t *test) {
    check_a_kill(test, false, harm_drawn(2, RANDOM_ANSWERS));
}

static void t_a_kill_right_after_the_exchange(ctest_t *test) {
    check_a_kill(test, true, 0);
}

static void t_a_kill_some_answers_after_the_exchange(ctest_t *test) {
    check_a_kill(test, true, harm_drawn(3, RANDOM_ANSWERS));
}

static bool the_first_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL;
}

static bool the_second_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.2.0\"") != NULL;
}

static void t_two_kills_and_the_first_one_stays(ctest_t *test) {
    CHECK(test, harm_lay((order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2}));
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && the_second_one_answers());
    life_kill();
    CHECK(test, life_start() && life_said("the program ended twice with this application") && the_first_one_answers());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_steps_000(ctest_t *test) { check_steps(test, 0); } static void t_steps_001(ctest_t *test) { check_steps(test, 1); }
static void t_steps_002(ctest_t *test) { check_steps(test, 2); } static void t_steps_003(ctest_t *test) { check_steps(test, 3); }
static void t_steps_004(ctest_t *test) { check_steps(test, 4); } static void t_steps_005(ctest_t *test) { check_steps(test, 5); }
static void t_steps_006(ctest_t *test) { check_steps(test, 6); } static void t_steps_007(ctest_t *test) { check_steps(test, 7); }
static void t_steps_008(ctest_t *test) { check_steps(test, 8); } static void t_steps_009(ctest_t *test) { check_steps(test, 9); }
static void t_steps_010(ctest_t *test) { check_steps(test, 10); } static void t_steps_011(ctest_t *test) { check_steps(test, 11); }
static void t_steps_012(ctest_t *test) { check_steps(test, 12); } static void t_steps_013(ctest_t *test) { check_steps(test, 13); }
static void t_steps_014(ctest_t *test) { check_steps(test, 14); } static void t_steps_015(ctest_t *test) { check_steps(test, 15); }
static void t_steps_016(ctest_t *test) { check_steps(test, 16); } static void t_steps_017(ctest_t *test) { check_steps(test, 17); }
static void t_steps_018(ctest_t *test) { check_steps(test, 18); } static void t_steps_019(ctest_t *test) { check_steps(test, 19); }
static void t_steps_020(ctest_t *test) { check_steps(test, 20); } static void t_steps_021(ctest_t *test) { check_steps(test, 21); }
static void t_steps_022(ctest_t *test) { check_steps(test, 22); } static void t_steps_023(ctest_t *test) { check_steps(test, 23); }
static void t_steps_024(ctest_t *test) { check_steps(test, 24); } static void t_steps_025(ctest_t *test) { check_steps(test, 25); }
static void t_steps_026(ctest_t *test) { check_steps(test, 26); } static void t_steps_027(ctest_t *test) { check_steps(test, 27); }
static void t_steps_028(ctest_t *test) { check_steps(test, 28); } static void t_steps_029(ctest_t *test) { check_steps(test, 29); }
static void t_steps_030(ctest_t *test) { check_steps(test, 30); } static void t_steps_031(ctest_t *test) { check_steps(test, 31); }
static void t_steps_032(ctest_t *test) { check_steps(test, 32); } static void t_steps_033(ctest_t *test) { check_steps(test, 33); }
static void t_steps_034(ctest_t *test) { check_steps(test, 34); } static void t_steps_035(ctest_t *test) { check_steps(test, 35); }
static void t_steps_036(ctest_t *test) { check_steps(test, 36); } static void t_steps_037(ctest_t *test) { check_steps(test, 37); }
static void t_steps_038(ctest_t *test) { check_steps(test, 38); } static void t_steps_039(ctest_t *test) { check_steps(test, 39); }
static void t_steps_040(ctest_t *test) { check_steps(test, 40); } static void t_steps_041(ctest_t *test) { check_steps(test, 41); }
static void t_steps_042(ctest_t *test) { check_steps(test, 42); } static void t_steps_043(ctest_t *test) { check_steps(test, 43); }
static void t_steps_044(ctest_t *test) { check_steps(test, 44); } static void t_steps_045(ctest_t *test) { check_steps(test, 45); }
static void t_steps_046(ctest_t *test) { check_steps(test, 46); } static void t_steps_047(ctest_t *test) { check_steps(test, 47); }
static void t_steps_048(ctest_t *test) { check_steps(test, 48); } static void t_steps_049(ctest_t *test) { check_steps(test, 49); }
static void t_steps_050(ctest_t *test) { check_steps(test, 50); } static void t_steps_051(ctest_t *test) { check_steps(test, 51); }
static void t_steps_052(ctest_t *test) { check_steps(test, 52); } static void t_steps_053(ctest_t *test) { check_steps(test, 53); }
static void t_steps_054(ctest_t *test) { check_steps(test, 54); } static void t_steps_055(ctest_t *test) { check_steps(test, 55); }
static void t_steps_056(ctest_t *test) { check_steps(test, 56); } static void t_steps_057(ctest_t *test) { check_steps(test, 57); }
static void t_steps_058(ctest_t *test) { check_steps(test, 58); } static void t_steps_059(ctest_t *test) { check_steps(test, 59); }
static void t_steps_060(ctest_t *test) { check_steps(test, 60); } static void t_steps_061(ctest_t *test) { check_steps(test, 61); }
static void t_steps_062(ctest_t *test) { check_steps(test, 62); } static void t_steps_063(ctest_t *test) { check_steps(test, 63); }
static void t_steps_064(ctest_t *test) { check_steps(test, 64); } static void t_steps_065(ctest_t *test) { check_steps(test, 65); }
static void t_steps_066(ctest_t *test) { check_steps(test, 66); } static void t_steps_067(ctest_t *test) { check_steps(test, 67); }
static void t_steps_068(ctest_t *test) { check_steps(test, 68); } static void t_steps_069(ctest_t *test) { check_steps(test, 69); }
static void t_steps_070(ctest_t *test) { check_steps(test, 70); } static void t_steps_071(ctest_t *test) { check_steps(test, 71); }
static void t_steps_072(ctest_t *test) { check_steps(test, 72); } static void t_steps_073(ctest_t *test) { check_steps(test, 73); }
static void t_steps_074(ctest_t *test) { check_steps(test, 74); } static void t_steps_075(ctest_t *test) { check_steps(test, 75); }
static void t_steps_076(ctest_t *test) { check_steps(test, 76); } static void t_steps_077(ctest_t *test) { check_steps(test, 77); }
static void t_steps_078(ctest_t *test) { check_steps(test, 78); } static void t_steps_079(ctest_t *test) { check_steps(test, 79); }
static void t_steps_080(ctest_t *test) { check_steps(test, 80); } static void t_steps_081(ctest_t *test) { check_steps(test, 81); }
static void t_steps_082(ctest_t *test) { check_steps(test, 82); } static void t_steps_083(ctest_t *test) { check_steps(test, 83); }
static void t_steps_084(ctest_t *test) { check_steps(test, 84); } static void t_steps_085(ctest_t *test) { check_steps(test, 85); }
static void t_steps_086(ctest_t *test) { check_steps(test, 86); } static void t_steps_087(ctest_t *test) { check_steps(test, 87); }
static void t_steps_088(ctest_t *test) { check_steps(test, 88); } static void t_steps_089(ctest_t *test) { check_steps(test, 89); }
static void t_steps_090(ctest_t *test) { check_steps(test, 90); } static void t_steps_091(ctest_t *test) { check_steps(test, 91); }
static void t_steps_092(ctest_t *test) { check_steps(test, 92); } static void t_steps_093(ctest_t *test) { check_steps(test, 93); }
static void t_steps_094(ctest_t *test) { check_steps(test, 94); } static void t_steps_095(ctest_t *test) { check_steps(test, 95); }
static void t_steps_096(ctest_t *test) { check_steps(test, 96); } static void t_steps_097(ctest_t *test) { check_steps(test, 97); }
static void t_steps_098(ctest_t *test) { check_steps(test, 98); } static void t_steps_099(ctest_t *test) { check_steps(test, 99); }
static void t_steps_100(ctest_t *test) { check_steps(test, 100); } static void t_steps_101(ctest_t *test) { check_steps(test, 101); }
static void t_steps_102(ctest_t *test) { check_steps(test, 102); } static void t_steps_103(ctest_t *test) { check_steps(test, 103); }
static void t_steps_104(ctest_t *test) { check_steps(test, 104); } static void t_steps_105(ctest_t *test) { check_steps(test, 105); }
static void t_steps_106(ctest_t *test) { check_steps(test, 106); } static void t_steps_107(ctest_t *test) { check_steps(test, 107); }
static void t_steps_108(ctest_t *test) { check_steps(test, 108); } static void t_steps_109(ctest_t *test) { check_steps(test, 109); }
static void t_steps_110(ctest_t *test) { check_steps(test, 110); } static void t_steps_111(ctest_t *test) { check_steps(test, 111); }
static void t_steps_112(ctest_t *test) { check_steps(test, 112); } static void t_steps_113(ctest_t *test) { check_steps(test, 113); }
static void t_steps_114(ctest_t *test) { check_steps(test, 114); } static void t_steps_115(ctest_t *test) { check_steps(test, 115); }
static void t_steps_116(ctest_t *test) { check_steps(test, 116); } static void t_steps_117(ctest_t *test) { check_steps(test, 117); }
static void t_steps_118(ctest_t *test) { check_steps(test, 118); } static void t_steps_119(ctest_t *test) { check_steps(test, 119); }
static void t_steps_120(ctest_t *test) { check_steps(test, 120); } static void t_steps_121(ctest_t *test) { check_steps(test, 121); }
static void t_steps_122(ctest_t *test) { check_steps(test, 122); } static void t_steps_123(ctest_t *test) { check_steps(test, 123); }
static void t_steps_124(ctest_t *test) { check_steps(test, 124); } static void t_steps_125(ctest_t *test) { check_steps(test, 125); }
static void t_steps_126(ctest_t *test) { check_steps(test, 126); } static void t_steps_127(ctest_t *test) { check_steps(test, 127); }
static void t_steps_128(ctest_t *test) { check_steps(test, 128); } static void t_steps_129(ctest_t *test) { check_steps(test, 129); }
static void t_steps_130(ctest_t *test) { check_steps(test, 130); } static void t_steps_131(ctest_t *test) { check_steps(test, 131); }
static void t_steps_132(ctest_t *test) { check_steps(test, 132); } static void t_steps_133(ctest_t *test) { check_steps(test, 133); }
static void t_steps_134(ctest_t *test) { check_steps(test, 134); } static void t_steps_135(ctest_t *test) { check_steps(test, 135); }
static void t_steps_136(ctest_t *test) { check_steps(test, 136); } static void t_steps_137(ctest_t *test) { check_steps(test, 137); }
static void t_steps_138(ctest_t *test) { check_steps(test, 138); } static void t_steps_139(ctest_t *test) { check_steps(test, 139); }
static void t_steps_140(ctest_t *test) { check_steps(test, 140); } static void t_steps_141(ctest_t *test) { check_steps(test, 141); }
static void t_steps_142(ctest_t *test) { check_steps(test, 142); } static void t_steps_143(ctest_t *test) { check_steps(test, 143); }
static void t_steps_144(ctest_t *test) { check_steps(test, 144); } static void t_steps_145(ctest_t *test) { check_steps(test, 145); }
static void t_steps_146(ctest_t *test) { check_steps(test, 146); } static void t_steps_147(ctest_t *test) { check_steps(test, 147); }
static void t_steps_148(ctest_t *test) { check_steps(test, 148); } static void t_steps_149(ctest_t *test) { check_steps(test, 149); }
static void t_steps_150(ctest_t *test) { check_steps(test, 150); } static void t_steps_151(ctest_t *test) { check_steps(test, 151); }
static void t_steps_152(ctest_t *test) { check_steps(test, 152); } static void t_steps_153(ctest_t *test) { check_steps(test, 153); }
static void t_steps_154(ctest_t *test) { check_steps(test, 154); } static void t_steps_155(ctest_t *test) { check_steps(test, 155); }
static void t_steps_156(ctest_t *test) { check_steps(test, 156); } static void t_steps_157(ctest_t *test) { check_steps(test, 157); }
static void t_steps_158(ctest_t *test) { check_steps(test, 158); } static void t_steps_159(ctest_t *test) { check_steps(test, 159); }
static void t_steps_160(ctest_t *test) { check_steps(test, 160); } static void t_steps_161(ctest_t *test) { check_steps(test, 161); }
static void t_steps_162(ctest_t *test) { check_steps(test, 162); } static void t_steps_163(ctest_t *test) { check_steps(test, 163); }
static void t_steps_164(ctest_t *test) { check_steps(test, 164); } static void t_steps_165(ctest_t *test) { check_steps(test, 165); }
static void t_steps_166(ctest_t *test) { check_steps(test, 166); } static void t_steps_167(ctest_t *test) { check_steps(test, 167); }
static void t_steps_168(ctest_t *test) { check_steps(test, 168); } static void t_steps_169(ctest_t *test) { check_steps(test, 169); }
static void t_steps_170(ctest_t *test) { check_steps(test, 170); } static void t_steps_171(ctest_t *test) { check_steps(test, 171); }
static void t_steps_172(ctest_t *test) { check_steps(test, 172); } static void t_steps_173(ctest_t *test) { check_steps(test, 173); }
static void t_steps_174(ctest_t *test) { check_steps(test, 174); } static void t_steps_175(ctest_t *test) { check_steps(test, 175); }
static void t_steps_176(ctest_t *test) { check_steps(test, 176); } static void t_steps_177(ctest_t *test) { check_steps(test, 177); }
static void t_steps_178(ctest_t *test) { check_steps(test, 178); } static void t_steps_179(ctest_t *test) { check_steps(test, 179); }
static void t_steps_180(ctest_t *test) { check_steps(test, 180); } static void t_steps_181(ctest_t *test) { check_steps(test, 181); }
static void t_steps_182(ctest_t *test) { check_steps(test, 182); } static void t_steps_183(ctest_t *test) { check_steps(test, 183); }
static void t_steps_184(ctest_t *test) { check_steps(test, 184); } static void t_steps_185(ctest_t *test) { check_steps(test, 185); }
static void t_steps_186(ctest_t *test) { check_steps(test, 186); } static void t_steps_187(ctest_t *test) { check_steps(test, 187); }
static void t_steps_188(ctest_t *test) { check_steps(test, 188); } static void t_steps_189(ctest_t *test) { check_steps(test, 189); }
static void t_steps_190(ctest_t *test) { check_steps(test, 190); } static void t_steps_191(ctest_t *test) { check_steps(test, 191); }
static void t_steps_192(ctest_t *test) { check_steps(test, 192); } static void t_steps_193(ctest_t *test) { check_steps(test, 193); }
static void t_steps_194(ctest_t *test) { check_steps(test, 194); } static void t_steps_195(ctest_t *test) { check_steps(test, 195); }
static void t_steps_196(ctest_t *test) { check_steps(test, 196); } static void t_steps_197(ctest_t *test) { check_steps(test, 197); }
static void t_steps_198(ctest_t *test) { check_steps(test, 198); } static void t_steps_199(ctest_t *test) { check_steps(test, 199); }
static void t_steps_200(ctest_t *test) { check_steps(test, 200); } static void t_steps_201(ctest_t *test) { check_steps(test, 201); }
static void t_steps_202(ctest_t *test) { check_steps(test, 202); } static void t_steps_203(ctest_t *test) { check_steps(test, 203); }
static void t_steps_204(ctest_t *test) { check_steps(test, 204); } static void t_steps_205(ctest_t *test) { check_steps(test, 205); }
static void t_steps_206(ctest_t *test) { check_steps(test, 206); } static void t_steps_207(ctest_t *test) { check_steps(test, 207); }
static void t_steps_208(ctest_t *test) { check_steps(test, 208); } static void t_steps_209(ctest_t *test) { check_steps(test, 209); }
static void t_steps_210(ctest_t *test) { check_steps(test, 210); } static void t_steps_211(ctest_t *test) { check_steps(test, 211); }
static void t_steps_212(ctest_t *test) { check_steps(test, 212); } static void t_steps_213(ctest_t *test) { check_steps(test, 213); }
static void t_steps_214(ctest_t *test) { check_steps(test, 214); } static void t_steps_215(ctest_t *test) { check_steps(test, 215); }
static void t_steps_216(ctest_t *test) { check_steps(test, 216); } static void t_steps_217(ctest_t *test) { check_steps(test, 217); }
static void t_steps_218(ctest_t *test) { check_steps(test, 218); } static void t_steps_219(ctest_t *test) { check_steps(test, 219); }
static void t_steps_220(ctest_t *test) { check_steps(test, 220); } static void t_steps_221(ctest_t *test) { check_steps(test, 221); }
static void t_steps_222(ctest_t *test) { check_steps(test, 222); } static void t_steps_223(ctest_t *test) { check_steps(test, 223); }
static void t_steps_224(ctest_t *test) { check_steps(test, 224); } static void t_steps_225(ctest_t *test) { check_steps(test, 225); }
static void t_steps_226(ctest_t *test) { check_steps(test, 226); } static void t_steps_227(ctest_t *test) { check_steps(test, 227); }
static void t_steps_228(ctest_t *test) { check_steps(test, 228); } static void t_steps_229(ctest_t *test) { check_steps(test, 229); }
static void t_steps_230(ctest_t *test) { check_steps(test, 230); } static void t_steps_231(ctest_t *test) { check_steps(test, 231); }
static void t_steps_232(ctest_t *test) { check_steps(test, 232); } static void t_steps_233(ctest_t *test) { check_steps(test, 233); }
static void t_steps_234(ctest_t *test) { check_steps(test, 234); } static void t_steps_235(ctest_t *test) { check_steps(test, 235); }
static void t_steps_236(ctest_t *test) { check_steps(test, 236); } static void t_steps_237(ctest_t *test) { check_steps(test, 237); }
static void t_steps_238(ctest_t *test) { check_steps(test, 238); } static void t_steps_239(ctest_t *test) { check_steps(test, 239); }
static void t_steps_240(ctest_t *test) { check_steps(test, 240); } static void t_steps_241(ctest_t *test) { check_steps(test, 241); }
static void t_steps_242(ctest_t *test) { check_steps(test, 242); } static void t_steps_243(ctest_t *test) { check_steps(test, 243); }
static void t_steps_244(ctest_t *test) { check_steps(test, 244); } static void t_steps_245(ctest_t *test) { check_steps(test, 245); }
static void t_steps_246(ctest_t *test) { check_steps(test, 246); } static void t_steps_247(ctest_t *test) { check_steps(test, 247); }
static void t_steps_248(ctest_t *test) { check_steps(test, 248); } static void t_steps_249(ctest_t *test) { check_steps(test, 249); }
static void t_steps_250(ctest_t *test) { check_steps(test, 250); } static void t_steps_251(ctest_t *test) { check_steps(test, 251); }
static void t_steps_252(ctest_t *test) { check_steps(test, 252); } static void t_steps_253(ctest_t *test) { check_steps(test, 253); }
static void t_steps_254(ctest_t *test) { check_steps(test, 254); } static void t_steps_255(ctest_t *test) { check_steps(test, 255); }
static void t_steps_256(ctest_t *test) { check_steps(test, 256); } static void t_steps_257(ctest_t *test) { check_steps(test, 257); }
static void t_steps_258(ctest_t *test) { check_steps(test, 258); } static void t_steps_259(ctest_t *test) { check_steps(test, 259); }
static void t_steps_260(ctest_t *test) { check_steps(test, 260); } static void t_steps_261(ctest_t *test) { check_steps(test, 261); }
static void t_steps_262(ctest_t *test) { check_steps(test, 262); } static void t_steps_263(ctest_t *test) { check_steps(test, 263); }
static void t_steps_264(ctest_t *test) { check_steps(test, 264); } static void t_steps_265(ctest_t *test) { check_steps(test, 265); }
static void t_steps_266(ctest_t *test) { check_steps(test, 266); } static void t_steps_267(ctest_t *test) { check_steps(test, 267); }
static void t_steps_268(ctest_t *test) { check_steps(test, 268); } static void t_steps_269(ctest_t *test) { check_steps(test, 269); }
static void t_steps_270(ctest_t *test) { check_steps(test, 270); } static void t_steps_271(ctest_t *test) { check_steps(test, 271); }
static void t_steps_272(ctest_t *test) { check_steps(test, 272); } static void t_steps_273(ctest_t *test) { check_steps(test, 273); }
static void t_steps_274(ctest_t *test) { check_steps(test, 274); } static void t_steps_275(ctest_t *test) { check_steps(test, 275); }
static void t_steps_276(ctest_t *test) { check_steps(test, 276); } static void t_steps_277(ctest_t *test) { check_steps(test, 277); }
static void t_steps_278(ctest_t *test) { check_steps(test, 278); } static void t_steps_279(ctest_t *test) { check_steps(test, 279); }
static void t_steps_280(ctest_t *test) { check_steps(test, 280); } static void t_steps_281(ctest_t *test) { check_steps(test, 281); }
static void t_steps_282(ctest_t *test) { check_steps(test, 282); } static void t_steps_283(ctest_t *test) { check_steps(test, 283); }
static void t_steps_284(ctest_t *test) { check_steps(test, 284); } static void t_steps_285(ctest_t *test) { check_steps(test, 285); }
static void t_steps_286(ctest_t *test) { check_steps(test, 286); } static void t_steps_287(ctest_t *test) { check_steps(test, 287); }
static void t_steps_288(ctest_t *test) { check_steps(test, 288); } static void t_steps_289(ctest_t *test) { check_steps(test, 289); }
static void t_steps_290(ctest_t *test) { check_steps(test, 290); } static void t_steps_291(ctest_t *test) { check_steps(test, 291); }
static void t_steps_292(ctest_t *test) { check_steps(test, 292); } static void t_steps_293(ctest_t *test) { check_steps(test, 293); }
static void t_steps_294(ctest_t *test) { check_steps(test, 294); } static void t_steps_295(ctest_t *test) { check_steps(test, 295); }
static void t_steps_296(ctest_t *test) { check_steps(test, 296); } static void t_steps_297(ctest_t *test) { check_steps(test, 297); }
static void t_steps_298(ctest_t *test) { check_steps(test, 298); } static void t_steps_299(ctest_t *test) { check_steps(test, 299); }
static void t_steps_300(ctest_t *test) { check_steps(test, 300); } static void t_steps_301(ctest_t *test) { check_steps(test, 301); }
static void t_steps_302(ctest_t *test) { check_steps(test, 302); } static void t_steps_303(ctest_t *test) { check_steps(test, 303); }
static void t_steps_304(ctest_t *test) { check_steps(test, 304); } static void t_steps_305(ctest_t *test) { check_steps(test, 305); }
static void t_steps_306(ctest_t *test) { check_steps(test, 306); } static void t_steps_307(ctest_t *test) { check_steps(test, 307); }
static void t_steps_308(ctest_t *test) { check_steps(test, 308); } static void t_steps_309(ctest_t *test) { check_steps(test, 309); }
static void t_steps_310(ctest_t *test) { check_steps(test, 310); } static void t_steps_311(ctest_t *test) { check_steps(test, 311); }
static void t_steps_312(ctest_t *test) { check_steps(test, 312); } static void t_steps_313(ctest_t *test) { check_steps(test, 313); }
static void t_steps_314(ctest_t *test) { check_steps(test, 314); } static void t_steps_315(ctest_t *test) { check_steps(test, 315); }
static void t_steps_316(ctest_t *test) { check_steps(test, 316); } static void t_steps_317(ctest_t *test) { check_steps(test, 317); }
static void t_steps_318(ctest_t *test) { check_steps(test, 318); } static void t_steps_319(ctest_t *test) { check_steps(test, 319); }
static void t_steps_320(ctest_t *test) { check_steps(test, 320); } static void t_steps_321(ctest_t *test) { check_steps(test, 321); }
static void t_steps_322(ctest_t *test) { check_steps(test, 322); } static void t_steps_323(ctest_t *test) { check_steps(test, 323); }
static void t_steps_324(ctest_t *test) { check_steps(test, 324); } static void t_steps_325(ctest_t *test) { check_steps(test, 325); }
static void t_steps_326(ctest_t *test) { check_steps(test, 326); } static void t_steps_327(ctest_t *test) { check_steps(test, 327); }
static void t_steps_328(ctest_t *test) { check_steps(test, 328); } static void t_steps_329(ctest_t *test) { check_steps(test, 329); }
static void t_steps_330(ctest_t *test) { check_steps(test, 330); } static void t_steps_331(ctest_t *test) { check_steps(test, 331); }
static void t_steps_332(ctest_t *test) { check_steps(test, 332); } static void t_steps_333(ctest_t *test) { check_steps(test, 333); }
static void t_steps_334(ctest_t *test) { check_steps(test, 334); } static void t_steps_335(ctest_t *test) { check_steps(test, 335); }
static void t_steps_336(ctest_t *test) { check_steps(test, 336); } static void t_steps_337(ctest_t *test) { check_steps(test, 337); }
static void t_steps_338(ctest_t *test) { check_steps(test, 338); } static void t_steps_339(ctest_t *test) { check_steps(test, 339); }
static void t_steps_340(ctest_t *test) { check_steps(test, 340); } static void t_steps_341(ctest_t *test) { check_steps(test, 341); }
static void t_steps_342(ctest_t *test) { check_steps(test, 342); } static void t_steps_343(ctest_t *test) { check_steps(test, 343); }
static void t_steps_344(ctest_t *test) { check_steps(test, 344); } static void t_steps_345(ctest_t *test) { check_steps(test, 345); }
static void t_steps_346(ctest_t *test) { check_steps(test, 346); } static void t_steps_347(ctest_t *test) { check_steps(test, 347); }
static void t_steps_348(ctest_t *test) { check_steps(test, 348); } static void t_steps_349(ctest_t *test) { check_steps(test, 349); }
static void t_steps_350(ctest_t *test) { check_steps(test, 350); } static void t_steps_351(ctest_t *test) { check_steps(test, 351); }
static void t_steps_352(ctest_t *test) { check_steps(test, 352); } static void t_steps_353(ctest_t *test) { check_steps(test, 353); }
static void t_steps_354(ctest_t *test) { check_steps(test, 354); } static void t_steps_355(ctest_t *test) { check_steps(test, 355); }
static void t_steps_356(ctest_t *test) { check_steps(test, 356); } static void t_steps_357(ctest_t *test) { check_steps(test, 357); }
static void t_steps_358(ctest_t *test) { check_steps(test, 358); } static void t_steps_359(ctest_t *test) { check_steps(test, 359); }

static const ctest_case_t cases[] = {
            {"a_kill_at_a_random_call", t_a_kill_at_a_random_call},
            {"a_kill_while_the_file_is_read", t_a_kill_while_the_file_is_read},
            {"a_kill_before_an_answer", t_a_kill_before_an_answer},
            {"a_kill_after_a_random_answer", t_a_kill_after_a_random_answer},
            {"a_kill_right_after_the_exchange", t_a_kill_right_after_the_exchange},
            {"a_kill_some_answers_after_the_exchange", t_a_kill_some_answers_after_the_exchange},
            {"two_kills_and_the_first_one_stays", t_two_kills_and_the_first_one_stays},
            {"steps_000", t_steps_000}, {"steps_001", t_steps_001}, {"steps_002", t_steps_002}, {"steps_003", t_steps_003},
            {"steps_004", t_steps_004}, {"steps_005", t_steps_005}, {"steps_006", t_steps_006}, {"steps_007", t_steps_007},
            {"steps_008", t_steps_008}, {"steps_009", t_steps_009}, {"steps_010", t_steps_010}, {"steps_011", t_steps_011},
            {"steps_012", t_steps_012}, {"steps_013", t_steps_013}, {"steps_014", t_steps_014}, {"steps_015", t_steps_015},
            {"steps_016", t_steps_016}, {"steps_017", t_steps_017}, {"steps_018", t_steps_018}, {"steps_019", t_steps_019},
            {"steps_020", t_steps_020}, {"steps_021", t_steps_021}, {"steps_022", t_steps_022}, {"steps_023", t_steps_023},
            {"steps_024", t_steps_024}, {"steps_025", t_steps_025}, {"steps_026", t_steps_026}, {"steps_027", t_steps_027},
            {"steps_028", t_steps_028}, {"steps_029", t_steps_029}, {"steps_030", t_steps_030}, {"steps_031", t_steps_031},
            {"steps_032", t_steps_032}, {"steps_033", t_steps_033}, {"steps_034", t_steps_034}, {"steps_035", t_steps_035},
            {"steps_036", t_steps_036}, {"steps_037", t_steps_037}, {"steps_038", t_steps_038}, {"steps_039", t_steps_039},
            {"steps_040", t_steps_040}, {"steps_041", t_steps_041}, {"steps_042", t_steps_042}, {"steps_043", t_steps_043},
            {"steps_044", t_steps_044}, {"steps_045", t_steps_045}, {"steps_046", t_steps_046}, {"steps_047", t_steps_047},
            {"steps_048", t_steps_048}, {"steps_049", t_steps_049}, {"steps_050", t_steps_050}, {"steps_051", t_steps_051},
            {"steps_052", t_steps_052}, {"steps_053", t_steps_053}, {"steps_054", t_steps_054}, {"steps_055", t_steps_055},
            {"steps_056", t_steps_056}, {"steps_057", t_steps_057}, {"steps_058", t_steps_058}, {"steps_059", t_steps_059},
            {"steps_060", t_steps_060}, {"steps_061", t_steps_061}, {"steps_062", t_steps_062}, {"steps_063", t_steps_063},
            {"steps_064", t_steps_064}, {"steps_065", t_steps_065}, {"steps_066", t_steps_066}, {"steps_067", t_steps_067},
            {"steps_068", t_steps_068}, {"steps_069", t_steps_069}, {"steps_070", t_steps_070}, {"steps_071", t_steps_071},
            {"steps_072", t_steps_072}, {"steps_073", t_steps_073}, {"steps_074", t_steps_074}, {"steps_075", t_steps_075},
            {"steps_076", t_steps_076}, {"steps_077", t_steps_077}, {"steps_078", t_steps_078}, {"steps_079", t_steps_079},
            {"steps_080", t_steps_080}, {"steps_081", t_steps_081}, {"steps_082", t_steps_082}, {"steps_083", t_steps_083},
            {"steps_084", t_steps_084}, {"steps_085", t_steps_085}, {"steps_086", t_steps_086}, {"steps_087", t_steps_087},
            {"steps_088", t_steps_088}, {"steps_089", t_steps_089}, {"steps_090", t_steps_090}, {"steps_091", t_steps_091},
            {"steps_092", t_steps_092}, {"steps_093", t_steps_093}, {"steps_094", t_steps_094}, {"steps_095", t_steps_095},
            {"steps_096", t_steps_096}, {"steps_097", t_steps_097}, {"steps_098", t_steps_098}, {"steps_099", t_steps_099},
            {"steps_100", t_steps_100}, {"steps_101", t_steps_101}, {"steps_102", t_steps_102}, {"steps_103", t_steps_103},
            {"steps_104", t_steps_104}, {"steps_105", t_steps_105}, {"steps_106", t_steps_106}, {"steps_107", t_steps_107},
            {"steps_108", t_steps_108}, {"steps_109", t_steps_109}, {"steps_110", t_steps_110}, {"steps_111", t_steps_111},
            {"steps_112", t_steps_112}, {"steps_113", t_steps_113}, {"steps_114", t_steps_114}, {"steps_115", t_steps_115},
            {"steps_116", t_steps_116}, {"steps_117", t_steps_117}, {"steps_118", t_steps_118}, {"steps_119", t_steps_119},
            {"steps_120", t_steps_120}, {"steps_121", t_steps_121}, {"steps_122", t_steps_122}, {"steps_123", t_steps_123},
            {"steps_124", t_steps_124}, {"steps_125", t_steps_125}, {"steps_126", t_steps_126}, {"steps_127", t_steps_127},
            {"steps_128", t_steps_128}, {"steps_129", t_steps_129}, {"steps_130", t_steps_130}, {"steps_131", t_steps_131},
            {"steps_132", t_steps_132}, {"steps_133", t_steps_133}, {"steps_134", t_steps_134}, {"steps_135", t_steps_135},
            {"steps_136", t_steps_136}, {"steps_137", t_steps_137}, {"steps_138", t_steps_138}, {"steps_139", t_steps_139},
            {"steps_140", t_steps_140}, {"steps_141", t_steps_141}, {"steps_142", t_steps_142}, {"steps_143", t_steps_143},
            {"steps_144", t_steps_144}, {"steps_145", t_steps_145}, {"steps_146", t_steps_146}, {"steps_147", t_steps_147},
            {"steps_148", t_steps_148}, {"steps_149", t_steps_149}, {"steps_150", t_steps_150}, {"steps_151", t_steps_151},
            {"steps_152", t_steps_152}, {"steps_153", t_steps_153}, {"steps_154", t_steps_154}, {"steps_155", t_steps_155},
            {"steps_156", t_steps_156}, {"steps_157", t_steps_157}, {"steps_158", t_steps_158}, {"steps_159", t_steps_159},
            {"steps_160", t_steps_160}, {"steps_161", t_steps_161}, {"steps_162", t_steps_162}, {"steps_163", t_steps_163},
            {"steps_164", t_steps_164}, {"steps_165", t_steps_165}, {"steps_166", t_steps_166}, {"steps_167", t_steps_167},
            {"steps_168", t_steps_168}, {"steps_169", t_steps_169}, {"steps_170", t_steps_170}, {"steps_171", t_steps_171},
            {"steps_172", t_steps_172}, {"steps_173", t_steps_173}, {"steps_174", t_steps_174}, {"steps_175", t_steps_175},
            {"steps_176", t_steps_176}, {"steps_177", t_steps_177}, {"steps_178", t_steps_178}, {"steps_179", t_steps_179},
            {"steps_180", t_steps_180}, {"steps_181", t_steps_181}, {"steps_182", t_steps_182}, {"steps_183", t_steps_183},
            {"steps_184", t_steps_184}, {"steps_185", t_steps_185}, {"steps_186", t_steps_186}, {"steps_187", t_steps_187},
            {"steps_188", t_steps_188}, {"steps_189", t_steps_189}, {"steps_190", t_steps_190}, {"steps_191", t_steps_191},
            {"steps_192", t_steps_192}, {"steps_193", t_steps_193}, {"steps_194", t_steps_194}, {"steps_195", t_steps_195},
            {"steps_196", t_steps_196}, {"steps_197", t_steps_197}, {"steps_198", t_steps_198}, {"steps_199", t_steps_199},
            {"steps_200", t_steps_200}, {"steps_201", t_steps_201}, {"steps_202", t_steps_202}, {"steps_203", t_steps_203},
            {"steps_204", t_steps_204}, {"steps_205", t_steps_205}, {"steps_206", t_steps_206}, {"steps_207", t_steps_207},
            {"steps_208", t_steps_208}, {"steps_209", t_steps_209}, {"steps_210", t_steps_210}, {"steps_211", t_steps_211},
            {"steps_212", t_steps_212}, {"steps_213", t_steps_213}, {"steps_214", t_steps_214}, {"steps_215", t_steps_215},
            {"steps_216", t_steps_216}, {"steps_217", t_steps_217}, {"steps_218", t_steps_218}, {"steps_219", t_steps_219},
            {"steps_220", t_steps_220}, {"steps_221", t_steps_221}, {"steps_222", t_steps_222}, {"steps_223", t_steps_223},
            {"steps_224", t_steps_224}, {"steps_225", t_steps_225}, {"steps_226", t_steps_226}, {"steps_227", t_steps_227},
            {"steps_228", t_steps_228}, {"steps_229", t_steps_229}, {"steps_230", t_steps_230}, {"steps_231", t_steps_231},
            {"steps_232", t_steps_232}, {"steps_233", t_steps_233}, {"steps_234", t_steps_234}, {"steps_235", t_steps_235},
            {"steps_236", t_steps_236}, {"steps_237", t_steps_237}, {"steps_238", t_steps_238}, {"steps_239", t_steps_239},
            {"steps_240", t_steps_240}, {"steps_241", t_steps_241}, {"steps_242", t_steps_242}, {"steps_243", t_steps_243},
            {"steps_244", t_steps_244}, {"steps_245", t_steps_245}, {"steps_246", t_steps_246}, {"steps_247", t_steps_247},
            {"steps_248", t_steps_248}, {"steps_249", t_steps_249}, {"steps_250", t_steps_250}, {"steps_251", t_steps_251},
            {"steps_252", t_steps_252}, {"steps_253", t_steps_253}, {"steps_254", t_steps_254}, {"steps_255", t_steps_255},
            {"steps_256", t_steps_256}, {"steps_257", t_steps_257}, {"steps_258", t_steps_258}, {"steps_259", t_steps_259},
            {"steps_260", t_steps_260}, {"steps_261", t_steps_261}, {"steps_262", t_steps_262}, {"steps_263", t_steps_263},
            {"steps_264", t_steps_264}, {"steps_265", t_steps_265}, {"steps_266", t_steps_266}, {"steps_267", t_steps_267},
            {"steps_268", t_steps_268}, {"steps_269", t_steps_269}, {"steps_270", t_steps_270}, {"steps_271", t_steps_271},
            {"steps_272", t_steps_272}, {"steps_273", t_steps_273}, {"steps_274", t_steps_274}, {"steps_275", t_steps_275},
            {"steps_276", t_steps_276}, {"steps_277", t_steps_277}, {"steps_278", t_steps_278}, {"steps_279", t_steps_279},
            {"steps_280", t_steps_280}, {"steps_281", t_steps_281}, {"steps_282", t_steps_282}, {"steps_283", t_steps_283},
            {"steps_284", t_steps_284}, {"steps_285", t_steps_285}, {"steps_286", t_steps_286}, {"steps_287", t_steps_287},
            {"steps_288", t_steps_288}, {"steps_289", t_steps_289}, {"steps_290", t_steps_290}, {"steps_291", t_steps_291},
            {"steps_292", t_steps_292}, {"steps_293", t_steps_293}, {"steps_294", t_steps_294}, {"steps_295", t_steps_295},
            {"steps_296", t_steps_296}, {"steps_297", t_steps_297}, {"steps_298", t_steps_298}, {"steps_299", t_steps_299},
            {"steps_300", t_steps_300}, {"steps_301", t_steps_301}, {"steps_302", t_steps_302}, {"steps_303", t_steps_303},
            {"steps_304", t_steps_304}, {"steps_305", t_steps_305}, {"steps_306", t_steps_306}, {"steps_307", t_steps_307},
            {"steps_308", t_steps_308}, {"steps_309", t_steps_309}, {"steps_310", t_steps_310}, {"steps_311", t_steps_311},
            {"steps_312", t_steps_312}, {"steps_313", t_steps_313}, {"steps_314", t_steps_314}, {"steps_315", t_steps_315},
            {"steps_316", t_steps_316}, {"steps_317", t_steps_317}, {"steps_318", t_steps_318}, {"steps_319", t_steps_319},
            {"steps_320", t_steps_320}, {"steps_321", t_steps_321}, {"steps_322", t_steps_322}, {"steps_323", t_steps_323},
            {"steps_324", t_steps_324}, {"steps_325", t_steps_325}, {"steps_326", t_steps_326}, {"steps_327", t_steps_327},
            {"steps_328", t_steps_328}, {"steps_329", t_steps_329}, {"steps_330", t_steps_330}, {"steps_331", t_steps_331},
            {"steps_332", t_steps_332}, {"steps_333", t_steps_333}, {"steps_334", t_steps_334}, {"steps_335", t_steps_335},
            {"steps_336", t_steps_336}, {"steps_337", t_steps_337}, {"steps_338", t_steps_338}, {"steps_339", t_steps_339},
            {"steps_340", t_steps_340}, {"steps_341", t_steps_341}, {"steps_342", t_steps_342}, {"steps_343", t_steps_343},
            {"steps_344", t_steps_344}, {"steps_345", t_steps_345}, {"steps_346", t_steps_346}, {"steps_347", t_steps_347},
            {"steps_348", t_steps_348}, {"steps_349", t_steps_349}, {"steps_350", t_steps_350}, {"steps_351", t_steps_351},
            {"steps_352", t_steps_352}, {"steps_353", t_steps_353}, {"steps_354", t_steps_354}, {"steps_355", t_steps_355},
            {"steps_356", t_steps_356}, {"steps_357", t_steps_357}, {"steps_358", t_steps_358}, {"steps_359", t_steps_359}};

int main(int count, char **words) {
    return ctest_run(count, words, "kill", cases, sizeof cases / sizeof cases[0]);
}
