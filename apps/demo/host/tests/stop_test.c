#include <stdint.h>

#include "apps/demo/host/tests/harm_kit.h"
#include "ctest/ctest.h"

enum { SHARES = 360, LEAST = 40, ENDS_WITHIN = 5000, RESTS_MOST = 50 };

static void check_stop(ctest_t *test, uint32_t first) {
    const steps_order order = {.harm = STEPS_STOP, .runs_on = ENDS_WITHIN, .rests_on = RESTS_MOST, .after_exchange = HARM_AFTER_EXCHANGE,
                               .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = LEAST}), "right");
}

static void t_stop_000(ctest_t *test) { check_stop(test, 0); } static void t_stop_001(ctest_t *test) { check_stop(test, 1); }
static void t_stop_002(ctest_t *test) { check_stop(test, 2); } static void t_stop_003(ctest_t *test) { check_stop(test, 3); }
static void t_stop_004(ctest_t *test) { check_stop(test, 4); } static void t_stop_005(ctest_t *test) { check_stop(test, 5); }
static void t_stop_006(ctest_t *test) { check_stop(test, 6); } static void t_stop_007(ctest_t *test) { check_stop(test, 7); }
static void t_stop_008(ctest_t *test) { check_stop(test, 8); } static void t_stop_009(ctest_t *test) { check_stop(test, 9); }
static void t_stop_010(ctest_t *test) { check_stop(test, 10); } static void t_stop_011(ctest_t *test) { check_stop(test, 11); }
static void t_stop_012(ctest_t *test) { check_stop(test, 12); } static void t_stop_013(ctest_t *test) { check_stop(test, 13); }
static void t_stop_014(ctest_t *test) { check_stop(test, 14); } static void t_stop_015(ctest_t *test) { check_stop(test, 15); }
static void t_stop_016(ctest_t *test) { check_stop(test, 16); } static void t_stop_017(ctest_t *test) { check_stop(test, 17); }
static void t_stop_018(ctest_t *test) { check_stop(test, 18); } static void t_stop_019(ctest_t *test) { check_stop(test, 19); }
static void t_stop_020(ctest_t *test) { check_stop(test, 20); } static void t_stop_021(ctest_t *test) { check_stop(test, 21); }
static void t_stop_022(ctest_t *test) { check_stop(test, 22); } static void t_stop_023(ctest_t *test) { check_stop(test, 23); }
static void t_stop_024(ctest_t *test) { check_stop(test, 24); } static void t_stop_025(ctest_t *test) { check_stop(test, 25); }
static void t_stop_026(ctest_t *test) { check_stop(test, 26); } static void t_stop_027(ctest_t *test) { check_stop(test, 27); }
static void t_stop_028(ctest_t *test) { check_stop(test, 28); } static void t_stop_029(ctest_t *test) { check_stop(test, 29); }
static void t_stop_030(ctest_t *test) { check_stop(test, 30); } static void t_stop_031(ctest_t *test) { check_stop(test, 31); }
static void t_stop_032(ctest_t *test) { check_stop(test, 32); } static void t_stop_033(ctest_t *test) { check_stop(test, 33); }
static void t_stop_034(ctest_t *test) { check_stop(test, 34); } static void t_stop_035(ctest_t *test) { check_stop(test, 35); }
static void t_stop_036(ctest_t *test) { check_stop(test, 36); } static void t_stop_037(ctest_t *test) { check_stop(test, 37); }
static void t_stop_038(ctest_t *test) { check_stop(test, 38); } static void t_stop_039(ctest_t *test) { check_stop(test, 39); }
static void t_stop_040(ctest_t *test) { check_stop(test, 40); } static void t_stop_041(ctest_t *test) { check_stop(test, 41); }
static void t_stop_042(ctest_t *test) { check_stop(test, 42); } static void t_stop_043(ctest_t *test) { check_stop(test, 43); }
static void t_stop_044(ctest_t *test) { check_stop(test, 44); } static void t_stop_045(ctest_t *test) { check_stop(test, 45); }
static void t_stop_046(ctest_t *test) { check_stop(test, 46); } static void t_stop_047(ctest_t *test) { check_stop(test, 47); }
static void t_stop_048(ctest_t *test) { check_stop(test, 48); } static void t_stop_049(ctest_t *test) { check_stop(test, 49); }
static void t_stop_050(ctest_t *test) { check_stop(test, 50); } static void t_stop_051(ctest_t *test) { check_stop(test, 51); }
static void t_stop_052(ctest_t *test) { check_stop(test, 52); } static void t_stop_053(ctest_t *test) { check_stop(test, 53); }
static void t_stop_054(ctest_t *test) { check_stop(test, 54); } static void t_stop_055(ctest_t *test) { check_stop(test, 55); }
static void t_stop_056(ctest_t *test) { check_stop(test, 56); } static void t_stop_057(ctest_t *test) { check_stop(test, 57); }
static void t_stop_058(ctest_t *test) { check_stop(test, 58); } static void t_stop_059(ctest_t *test) { check_stop(test, 59); }
static void t_stop_060(ctest_t *test) { check_stop(test, 60); } static void t_stop_061(ctest_t *test) { check_stop(test, 61); }
static void t_stop_062(ctest_t *test) { check_stop(test, 62); } static void t_stop_063(ctest_t *test) { check_stop(test, 63); }
static void t_stop_064(ctest_t *test) { check_stop(test, 64); } static void t_stop_065(ctest_t *test) { check_stop(test, 65); }
static void t_stop_066(ctest_t *test) { check_stop(test, 66); } static void t_stop_067(ctest_t *test) { check_stop(test, 67); }
static void t_stop_068(ctest_t *test) { check_stop(test, 68); } static void t_stop_069(ctest_t *test) { check_stop(test, 69); }
static void t_stop_070(ctest_t *test) { check_stop(test, 70); } static void t_stop_071(ctest_t *test) { check_stop(test, 71); }
static void t_stop_072(ctest_t *test) { check_stop(test, 72); } static void t_stop_073(ctest_t *test) { check_stop(test, 73); }
static void t_stop_074(ctest_t *test) { check_stop(test, 74); } static void t_stop_075(ctest_t *test) { check_stop(test, 75); }
static void t_stop_076(ctest_t *test) { check_stop(test, 76); } static void t_stop_077(ctest_t *test) { check_stop(test, 77); }
static void t_stop_078(ctest_t *test) { check_stop(test, 78); } static void t_stop_079(ctest_t *test) { check_stop(test, 79); }
static void t_stop_080(ctest_t *test) { check_stop(test, 80); } static void t_stop_081(ctest_t *test) { check_stop(test, 81); }
static void t_stop_082(ctest_t *test) { check_stop(test, 82); } static void t_stop_083(ctest_t *test) { check_stop(test, 83); }
static void t_stop_084(ctest_t *test) { check_stop(test, 84); } static void t_stop_085(ctest_t *test) { check_stop(test, 85); }
static void t_stop_086(ctest_t *test) { check_stop(test, 86); } static void t_stop_087(ctest_t *test) { check_stop(test, 87); }
static void t_stop_088(ctest_t *test) { check_stop(test, 88); } static void t_stop_089(ctest_t *test) { check_stop(test, 89); }
static void t_stop_090(ctest_t *test) { check_stop(test, 90); } static void t_stop_091(ctest_t *test) { check_stop(test, 91); }
static void t_stop_092(ctest_t *test) { check_stop(test, 92); } static void t_stop_093(ctest_t *test) { check_stop(test, 93); }
static void t_stop_094(ctest_t *test) { check_stop(test, 94); } static void t_stop_095(ctest_t *test) { check_stop(test, 95); }
static void t_stop_096(ctest_t *test) { check_stop(test, 96); } static void t_stop_097(ctest_t *test) { check_stop(test, 97); }
static void t_stop_098(ctest_t *test) { check_stop(test, 98); } static void t_stop_099(ctest_t *test) { check_stop(test, 99); }
static void t_stop_100(ctest_t *test) { check_stop(test, 100); } static void t_stop_101(ctest_t *test) { check_stop(test, 101); }
static void t_stop_102(ctest_t *test) { check_stop(test, 102); } static void t_stop_103(ctest_t *test) { check_stop(test, 103); }
static void t_stop_104(ctest_t *test) { check_stop(test, 104); } static void t_stop_105(ctest_t *test) { check_stop(test, 105); }
static void t_stop_106(ctest_t *test) { check_stop(test, 106); } static void t_stop_107(ctest_t *test) { check_stop(test, 107); }
static void t_stop_108(ctest_t *test) { check_stop(test, 108); } static void t_stop_109(ctest_t *test) { check_stop(test, 109); }
static void t_stop_110(ctest_t *test) { check_stop(test, 110); } static void t_stop_111(ctest_t *test) { check_stop(test, 111); }
static void t_stop_112(ctest_t *test) { check_stop(test, 112); } static void t_stop_113(ctest_t *test) { check_stop(test, 113); }
static void t_stop_114(ctest_t *test) { check_stop(test, 114); } static void t_stop_115(ctest_t *test) { check_stop(test, 115); }
static void t_stop_116(ctest_t *test) { check_stop(test, 116); } static void t_stop_117(ctest_t *test) { check_stop(test, 117); }
static void t_stop_118(ctest_t *test) { check_stop(test, 118); } static void t_stop_119(ctest_t *test) { check_stop(test, 119); }
static void t_stop_120(ctest_t *test) { check_stop(test, 120); } static void t_stop_121(ctest_t *test) { check_stop(test, 121); }
static void t_stop_122(ctest_t *test) { check_stop(test, 122); } static void t_stop_123(ctest_t *test) { check_stop(test, 123); }
static void t_stop_124(ctest_t *test) { check_stop(test, 124); } static void t_stop_125(ctest_t *test) { check_stop(test, 125); }
static void t_stop_126(ctest_t *test) { check_stop(test, 126); } static void t_stop_127(ctest_t *test) { check_stop(test, 127); }
static void t_stop_128(ctest_t *test) { check_stop(test, 128); } static void t_stop_129(ctest_t *test) { check_stop(test, 129); }
static void t_stop_130(ctest_t *test) { check_stop(test, 130); } static void t_stop_131(ctest_t *test) { check_stop(test, 131); }
static void t_stop_132(ctest_t *test) { check_stop(test, 132); } static void t_stop_133(ctest_t *test) { check_stop(test, 133); }
static void t_stop_134(ctest_t *test) { check_stop(test, 134); } static void t_stop_135(ctest_t *test) { check_stop(test, 135); }
static void t_stop_136(ctest_t *test) { check_stop(test, 136); } static void t_stop_137(ctest_t *test) { check_stop(test, 137); }
static void t_stop_138(ctest_t *test) { check_stop(test, 138); } static void t_stop_139(ctest_t *test) { check_stop(test, 139); }
static void t_stop_140(ctest_t *test) { check_stop(test, 140); } static void t_stop_141(ctest_t *test) { check_stop(test, 141); }
static void t_stop_142(ctest_t *test) { check_stop(test, 142); } static void t_stop_143(ctest_t *test) { check_stop(test, 143); }
static void t_stop_144(ctest_t *test) { check_stop(test, 144); } static void t_stop_145(ctest_t *test) { check_stop(test, 145); }
static void t_stop_146(ctest_t *test) { check_stop(test, 146); } static void t_stop_147(ctest_t *test) { check_stop(test, 147); }
static void t_stop_148(ctest_t *test) { check_stop(test, 148); } static void t_stop_149(ctest_t *test) { check_stop(test, 149); }
static void t_stop_150(ctest_t *test) { check_stop(test, 150); } static void t_stop_151(ctest_t *test) { check_stop(test, 151); }
static void t_stop_152(ctest_t *test) { check_stop(test, 152); } static void t_stop_153(ctest_t *test) { check_stop(test, 153); }
static void t_stop_154(ctest_t *test) { check_stop(test, 154); } static void t_stop_155(ctest_t *test) { check_stop(test, 155); }
static void t_stop_156(ctest_t *test) { check_stop(test, 156); } static void t_stop_157(ctest_t *test) { check_stop(test, 157); }
static void t_stop_158(ctest_t *test) { check_stop(test, 158); } static void t_stop_159(ctest_t *test) { check_stop(test, 159); }
static void t_stop_160(ctest_t *test) { check_stop(test, 160); } static void t_stop_161(ctest_t *test) { check_stop(test, 161); }
static void t_stop_162(ctest_t *test) { check_stop(test, 162); } static void t_stop_163(ctest_t *test) { check_stop(test, 163); }
static void t_stop_164(ctest_t *test) { check_stop(test, 164); } static void t_stop_165(ctest_t *test) { check_stop(test, 165); }
static void t_stop_166(ctest_t *test) { check_stop(test, 166); } static void t_stop_167(ctest_t *test) { check_stop(test, 167); }
static void t_stop_168(ctest_t *test) { check_stop(test, 168); } static void t_stop_169(ctest_t *test) { check_stop(test, 169); }
static void t_stop_170(ctest_t *test) { check_stop(test, 170); } static void t_stop_171(ctest_t *test) { check_stop(test, 171); }
static void t_stop_172(ctest_t *test) { check_stop(test, 172); } static void t_stop_173(ctest_t *test) { check_stop(test, 173); }
static void t_stop_174(ctest_t *test) { check_stop(test, 174); } static void t_stop_175(ctest_t *test) { check_stop(test, 175); }
static void t_stop_176(ctest_t *test) { check_stop(test, 176); } static void t_stop_177(ctest_t *test) { check_stop(test, 177); }
static void t_stop_178(ctest_t *test) { check_stop(test, 178); } static void t_stop_179(ctest_t *test) { check_stop(test, 179); }
static void t_stop_180(ctest_t *test) { check_stop(test, 180); } static void t_stop_181(ctest_t *test) { check_stop(test, 181); }
static void t_stop_182(ctest_t *test) { check_stop(test, 182); } static void t_stop_183(ctest_t *test) { check_stop(test, 183); }
static void t_stop_184(ctest_t *test) { check_stop(test, 184); } static void t_stop_185(ctest_t *test) { check_stop(test, 185); }
static void t_stop_186(ctest_t *test) { check_stop(test, 186); } static void t_stop_187(ctest_t *test) { check_stop(test, 187); }
static void t_stop_188(ctest_t *test) { check_stop(test, 188); } static void t_stop_189(ctest_t *test) { check_stop(test, 189); }
static void t_stop_190(ctest_t *test) { check_stop(test, 190); } static void t_stop_191(ctest_t *test) { check_stop(test, 191); }
static void t_stop_192(ctest_t *test) { check_stop(test, 192); } static void t_stop_193(ctest_t *test) { check_stop(test, 193); }
static void t_stop_194(ctest_t *test) { check_stop(test, 194); } static void t_stop_195(ctest_t *test) { check_stop(test, 195); }
static void t_stop_196(ctest_t *test) { check_stop(test, 196); } static void t_stop_197(ctest_t *test) { check_stop(test, 197); }
static void t_stop_198(ctest_t *test) { check_stop(test, 198); } static void t_stop_199(ctest_t *test) { check_stop(test, 199); }
static void t_stop_200(ctest_t *test) { check_stop(test, 200); } static void t_stop_201(ctest_t *test) { check_stop(test, 201); }
static void t_stop_202(ctest_t *test) { check_stop(test, 202); } static void t_stop_203(ctest_t *test) { check_stop(test, 203); }
static void t_stop_204(ctest_t *test) { check_stop(test, 204); } static void t_stop_205(ctest_t *test) { check_stop(test, 205); }
static void t_stop_206(ctest_t *test) { check_stop(test, 206); } static void t_stop_207(ctest_t *test) { check_stop(test, 207); }
static void t_stop_208(ctest_t *test) { check_stop(test, 208); } static void t_stop_209(ctest_t *test) { check_stop(test, 209); }
static void t_stop_210(ctest_t *test) { check_stop(test, 210); } static void t_stop_211(ctest_t *test) { check_stop(test, 211); }
static void t_stop_212(ctest_t *test) { check_stop(test, 212); } static void t_stop_213(ctest_t *test) { check_stop(test, 213); }
static void t_stop_214(ctest_t *test) { check_stop(test, 214); } static void t_stop_215(ctest_t *test) { check_stop(test, 215); }
static void t_stop_216(ctest_t *test) { check_stop(test, 216); } static void t_stop_217(ctest_t *test) { check_stop(test, 217); }
static void t_stop_218(ctest_t *test) { check_stop(test, 218); } static void t_stop_219(ctest_t *test) { check_stop(test, 219); }
static void t_stop_220(ctest_t *test) { check_stop(test, 220); } static void t_stop_221(ctest_t *test) { check_stop(test, 221); }
static void t_stop_222(ctest_t *test) { check_stop(test, 222); } static void t_stop_223(ctest_t *test) { check_stop(test, 223); }
static void t_stop_224(ctest_t *test) { check_stop(test, 224); } static void t_stop_225(ctest_t *test) { check_stop(test, 225); }
static void t_stop_226(ctest_t *test) { check_stop(test, 226); } static void t_stop_227(ctest_t *test) { check_stop(test, 227); }
static void t_stop_228(ctest_t *test) { check_stop(test, 228); } static void t_stop_229(ctest_t *test) { check_stop(test, 229); }
static void t_stop_230(ctest_t *test) { check_stop(test, 230); } static void t_stop_231(ctest_t *test) { check_stop(test, 231); }
static void t_stop_232(ctest_t *test) { check_stop(test, 232); } static void t_stop_233(ctest_t *test) { check_stop(test, 233); }
static void t_stop_234(ctest_t *test) { check_stop(test, 234); } static void t_stop_235(ctest_t *test) { check_stop(test, 235); }
static void t_stop_236(ctest_t *test) { check_stop(test, 236); } static void t_stop_237(ctest_t *test) { check_stop(test, 237); }
static void t_stop_238(ctest_t *test) { check_stop(test, 238); } static void t_stop_239(ctest_t *test) { check_stop(test, 239); }
static void t_stop_240(ctest_t *test) { check_stop(test, 240); } static void t_stop_241(ctest_t *test) { check_stop(test, 241); }
static void t_stop_242(ctest_t *test) { check_stop(test, 242); } static void t_stop_243(ctest_t *test) { check_stop(test, 243); }
static void t_stop_244(ctest_t *test) { check_stop(test, 244); } static void t_stop_245(ctest_t *test) { check_stop(test, 245); }
static void t_stop_246(ctest_t *test) { check_stop(test, 246); } static void t_stop_247(ctest_t *test) { check_stop(test, 247); }
static void t_stop_248(ctest_t *test) { check_stop(test, 248); } static void t_stop_249(ctest_t *test) { check_stop(test, 249); }
static void t_stop_250(ctest_t *test) { check_stop(test, 250); } static void t_stop_251(ctest_t *test) { check_stop(test, 251); }
static void t_stop_252(ctest_t *test) { check_stop(test, 252); } static void t_stop_253(ctest_t *test) { check_stop(test, 253); }
static void t_stop_254(ctest_t *test) { check_stop(test, 254); } static void t_stop_255(ctest_t *test) { check_stop(test, 255); }
static void t_stop_256(ctest_t *test) { check_stop(test, 256); } static void t_stop_257(ctest_t *test) { check_stop(test, 257); }
static void t_stop_258(ctest_t *test) { check_stop(test, 258); } static void t_stop_259(ctest_t *test) { check_stop(test, 259); }
static void t_stop_260(ctest_t *test) { check_stop(test, 260); } static void t_stop_261(ctest_t *test) { check_stop(test, 261); }
static void t_stop_262(ctest_t *test) { check_stop(test, 262); } static void t_stop_263(ctest_t *test) { check_stop(test, 263); }
static void t_stop_264(ctest_t *test) { check_stop(test, 264); } static void t_stop_265(ctest_t *test) { check_stop(test, 265); }
static void t_stop_266(ctest_t *test) { check_stop(test, 266); } static void t_stop_267(ctest_t *test) { check_stop(test, 267); }
static void t_stop_268(ctest_t *test) { check_stop(test, 268); } static void t_stop_269(ctest_t *test) { check_stop(test, 269); }
static void t_stop_270(ctest_t *test) { check_stop(test, 270); } static void t_stop_271(ctest_t *test) { check_stop(test, 271); }
static void t_stop_272(ctest_t *test) { check_stop(test, 272); } static void t_stop_273(ctest_t *test) { check_stop(test, 273); }
static void t_stop_274(ctest_t *test) { check_stop(test, 274); } static void t_stop_275(ctest_t *test) { check_stop(test, 275); }
static void t_stop_276(ctest_t *test) { check_stop(test, 276); } static void t_stop_277(ctest_t *test) { check_stop(test, 277); }
static void t_stop_278(ctest_t *test) { check_stop(test, 278); } static void t_stop_279(ctest_t *test) { check_stop(test, 279); }
static void t_stop_280(ctest_t *test) { check_stop(test, 280); } static void t_stop_281(ctest_t *test) { check_stop(test, 281); }
static void t_stop_282(ctest_t *test) { check_stop(test, 282); } static void t_stop_283(ctest_t *test) { check_stop(test, 283); }
static void t_stop_284(ctest_t *test) { check_stop(test, 284); } static void t_stop_285(ctest_t *test) { check_stop(test, 285); }
static void t_stop_286(ctest_t *test) { check_stop(test, 286); } static void t_stop_287(ctest_t *test) { check_stop(test, 287); }
static void t_stop_288(ctest_t *test) { check_stop(test, 288); } static void t_stop_289(ctest_t *test) { check_stop(test, 289); }
static void t_stop_290(ctest_t *test) { check_stop(test, 290); } static void t_stop_291(ctest_t *test) { check_stop(test, 291); }
static void t_stop_292(ctest_t *test) { check_stop(test, 292); } static void t_stop_293(ctest_t *test) { check_stop(test, 293); }
static void t_stop_294(ctest_t *test) { check_stop(test, 294); } static void t_stop_295(ctest_t *test) { check_stop(test, 295); }
static void t_stop_296(ctest_t *test) { check_stop(test, 296); } static void t_stop_297(ctest_t *test) { check_stop(test, 297); }
static void t_stop_298(ctest_t *test) { check_stop(test, 298); } static void t_stop_299(ctest_t *test) { check_stop(test, 299); }
static void t_stop_300(ctest_t *test) { check_stop(test, 300); } static void t_stop_301(ctest_t *test) { check_stop(test, 301); }
static void t_stop_302(ctest_t *test) { check_stop(test, 302); } static void t_stop_303(ctest_t *test) { check_stop(test, 303); }
static void t_stop_304(ctest_t *test) { check_stop(test, 304); } static void t_stop_305(ctest_t *test) { check_stop(test, 305); }
static void t_stop_306(ctest_t *test) { check_stop(test, 306); } static void t_stop_307(ctest_t *test) { check_stop(test, 307); }
static void t_stop_308(ctest_t *test) { check_stop(test, 308); } static void t_stop_309(ctest_t *test) { check_stop(test, 309); }
static void t_stop_310(ctest_t *test) { check_stop(test, 310); } static void t_stop_311(ctest_t *test) { check_stop(test, 311); }
static void t_stop_312(ctest_t *test) { check_stop(test, 312); } static void t_stop_313(ctest_t *test) { check_stop(test, 313); }
static void t_stop_314(ctest_t *test) { check_stop(test, 314); } static void t_stop_315(ctest_t *test) { check_stop(test, 315); }
static void t_stop_316(ctest_t *test) { check_stop(test, 316); } static void t_stop_317(ctest_t *test) { check_stop(test, 317); }
static void t_stop_318(ctest_t *test) { check_stop(test, 318); } static void t_stop_319(ctest_t *test) { check_stop(test, 319); }
static void t_stop_320(ctest_t *test) { check_stop(test, 320); } static void t_stop_321(ctest_t *test) { check_stop(test, 321); }
static void t_stop_322(ctest_t *test) { check_stop(test, 322); } static void t_stop_323(ctest_t *test) { check_stop(test, 323); }
static void t_stop_324(ctest_t *test) { check_stop(test, 324); } static void t_stop_325(ctest_t *test) { check_stop(test, 325); }
static void t_stop_326(ctest_t *test) { check_stop(test, 326); } static void t_stop_327(ctest_t *test) { check_stop(test, 327); }
static void t_stop_328(ctest_t *test) { check_stop(test, 328); } static void t_stop_329(ctest_t *test) { check_stop(test, 329); }
static void t_stop_330(ctest_t *test) { check_stop(test, 330); } static void t_stop_331(ctest_t *test) { check_stop(test, 331); }
static void t_stop_332(ctest_t *test) { check_stop(test, 332); } static void t_stop_333(ctest_t *test) { check_stop(test, 333); }
static void t_stop_334(ctest_t *test) { check_stop(test, 334); } static void t_stop_335(ctest_t *test) { check_stop(test, 335); }
static void t_stop_336(ctest_t *test) { check_stop(test, 336); } static void t_stop_337(ctest_t *test) { check_stop(test, 337); }
static void t_stop_338(ctest_t *test) { check_stop(test, 338); } static void t_stop_339(ctest_t *test) { check_stop(test, 339); }
static void t_stop_340(ctest_t *test) { check_stop(test, 340); } static void t_stop_341(ctest_t *test) { check_stop(test, 341); }
static void t_stop_342(ctest_t *test) { check_stop(test, 342); } static void t_stop_343(ctest_t *test) { check_stop(test, 343); }
static void t_stop_344(ctest_t *test) { check_stop(test, 344); } static void t_stop_345(ctest_t *test) { check_stop(test, 345); }
static void t_stop_346(ctest_t *test) { check_stop(test, 346); } static void t_stop_347(ctest_t *test) { check_stop(test, 347); }
static void t_stop_348(ctest_t *test) { check_stop(test, 348); } static void t_stop_349(ctest_t *test) { check_stop(test, 349); }
static void t_stop_350(ctest_t *test) { check_stop(test, 350); } static void t_stop_351(ctest_t *test) { check_stop(test, 351); }
static void t_stop_352(ctest_t *test) { check_stop(test, 352); } static void t_stop_353(ctest_t *test) { check_stop(test, 353); }
static void t_stop_354(ctest_t *test) { check_stop(test, 354); } static void t_stop_355(ctest_t *test) { check_stop(test, 355); }
static void t_stop_356(ctest_t *test) { check_stop(test, 356); } static void t_stop_357(ctest_t *test) { check_stop(test, 357); }
static void t_stop_358(ctest_t *test) { check_stop(test, 358); } static void t_stop_359(ctest_t *test) { check_stop(test, 359); }

static const ctest_case_t cases[] = {
            {"stop_000", t_stop_000}, {"stop_001", t_stop_001}, {"stop_002", t_stop_002}, {"stop_003", t_stop_003},
            {"stop_004", t_stop_004}, {"stop_005", t_stop_005}, {"stop_006", t_stop_006}, {"stop_007", t_stop_007},
            {"stop_008", t_stop_008}, {"stop_009", t_stop_009}, {"stop_010", t_stop_010}, {"stop_011", t_stop_011},
            {"stop_012", t_stop_012}, {"stop_013", t_stop_013}, {"stop_014", t_stop_014}, {"stop_015", t_stop_015},
            {"stop_016", t_stop_016}, {"stop_017", t_stop_017}, {"stop_018", t_stop_018}, {"stop_019", t_stop_019},
            {"stop_020", t_stop_020}, {"stop_021", t_stop_021}, {"stop_022", t_stop_022}, {"stop_023", t_stop_023},
            {"stop_024", t_stop_024}, {"stop_025", t_stop_025}, {"stop_026", t_stop_026}, {"stop_027", t_stop_027},
            {"stop_028", t_stop_028}, {"stop_029", t_stop_029}, {"stop_030", t_stop_030}, {"stop_031", t_stop_031},
            {"stop_032", t_stop_032}, {"stop_033", t_stop_033}, {"stop_034", t_stop_034}, {"stop_035", t_stop_035},
            {"stop_036", t_stop_036}, {"stop_037", t_stop_037}, {"stop_038", t_stop_038}, {"stop_039", t_stop_039},
            {"stop_040", t_stop_040}, {"stop_041", t_stop_041}, {"stop_042", t_stop_042}, {"stop_043", t_stop_043},
            {"stop_044", t_stop_044}, {"stop_045", t_stop_045}, {"stop_046", t_stop_046}, {"stop_047", t_stop_047},
            {"stop_048", t_stop_048}, {"stop_049", t_stop_049}, {"stop_050", t_stop_050}, {"stop_051", t_stop_051},
            {"stop_052", t_stop_052}, {"stop_053", t_stop_053}, {"stop_054", t_stop_054}, {"stop_055", t_stop_055},
            {"stop_056", t_stop_056}, {"stop_057", t_stop_057}, {"stop_058", t_stop_058}, {"stop_059", t_stop_059},
            {"stop_060", t_stop_060}, {"stop_061", t_stop_061}, {"stop_062", t_stop_062}, {"stop_063", t_stop_063},
            {"stop_064", t_stop_064}, {"stop_065", t_stop_065}, {"stop_066", t_stop_066}, {"stop_067", t_stop_067},
            {"stop_068", t_stop_068}, {"stop_069", t_stop_069}, {"stop_070", t_stop_070}, {"stop_071", t_stop_071},
            {"stop_072", t_stop_072}, {"stop_073", t_stop_073}, {"stop_074", t_stop_074}, {"stop_075", t_stop_075},
            {"stop_076", t_stop_076}, {"stop_077", t_stop_077}, {"stop_078", t_stop_078}, {"stop_079", t_stop_079},
            {"stop_080", t_stop_080}, {"stop_081", t_stop_081}, {"stop_082", t_stop_082}, {"stop_083", t_stop_083},
            {"stop_084", t_stop_084}, {"stop_085", t_stop_085}, {"stop_086", t_stop_086}, {"stop_087", t_stop_087},
            {"stop_088", t_stop_088}, {"stop_089", t_stop_089}, {"stop_090", t_stop_090}, {"stop_091", t_stop_091},
            {"stop_092", t_stop_092}, {"stop_093", t_stop_093}, {"stop_094", t_stop_094}, {"stop_095", t_stop_095},
            {"stop_096", t_stop_096}, {"stop_097", t_stop_097}, {"stop_098", t_stop_098}, {"stop_099", t_stop_099},
            {"stop_100", t_stop_100}, {"stop_101", t_stop_101}, {"stop_102", t_stop_102}, {"stop_103", t_stop_103},
            {"stop_104", t_stop_104}, {"stop_105", t_stop_105}, {"stop_106", t_stop_106}, {"stop_107", t_stop_107},
            {"stop_108", t_stop_108}, {"stop_109", t_stop_109}, {"stop_110", t_stop_110}, {"stop_111", t_stop_111},
            {"stop_112", t_stop_112}, {"stop_113", t_stop_113}, {"stop_114", t_stop_114}, {"stop_115", t_stop_115},
            {"stop_116", t_stop_116}, {"stop_117", t_stop_117}, {"stop_118", t_stop_118}, {"stop_119", t_stop_119},
            {"stop_120", t_stop_120}, {"stop_121", t_stop_121}, {"stop_122", t_stop_122}, {"stop_123", t_stop_123},
            {"stop_124", t_stop_124}, {"stop_125", t_stop_125}, {"stop_126", t_stop_126}, {"stop_127", t_stop_127},
            {"stop_128", t_stop_128}, {"stop_129", t_stop_129}, {"stop_130", t_stop_130}, {"stop_131", t_stop_131},
            {"stop_132", t_stop_132}, {"stop_133", t_stop_133}, {"stop_134", t_stop_134}, {"stop_135", t_stop_135},
            {"stop_136", t_stop_136}, {"stop_137", t_stop_137}, {"stop_138", t_stop_138}, {"stop_139", t_stop_139},
            {"stop_140", t_stop_140}, {"stop_141", t_stop_141}, {"stop_142", t_stop_142}, {"stop_143", t_stop_143},
            {"stop_144", t_stop_144}, {"stop_145", t_stop_145}, {"stop_146", t_stop_146}, {"stop_147", t_stop_147},
            {"stop_148", t_stop_148}, {"stop_149", t_stop_149}, {"stop_150", t_stop_150}, {"stop_151", t_stop_151},
            {"stop_152", t_stop_152}, {"stop_153", t_stop_153}, {"stop_154", t_stop_154}, {"stop_155", t_stop_155},
            {"stop_156", t_stop_156}, {"stop_157", t_stop_157}, {"stop_158", t_stop_158}, {"stop_159", t_stop_159},
            {"stop_160", t_stop_160}, {"stop_161", t_stop_161}, {"stop_162", t_stop_162}, {"stop_163", t_stop_163},
            {"stop_164", t_stop_164}, {"stop_165", t_stop_165}, {"stop_166", t_stop_166}, {"stop_167", t_stop_167},
            {"stop_168", t_stop_168}, {"stop_169", t_stop_169}, {"stop_170", t_stop_170}, {"stop_171", t_stop_171},
            {"stop_172", t_stop_172}, {"stop_173", t_stop_173}, {"stop_174", t_stop_174}, {"stop_175", t_stop_175},
            {"stop_176", t_stop_176}, {"stop_177", t_stop_177}, {"stop_178", t_stop_178}, {"stop_179", t_stop_179},
            {"stop_180", t_stop_180}, {"stop_181", t_stop_181}, {"stop_182", t_stop_182}, {"stop_183", t_stop_183},
            {"stop_184", t_stop_184}, {"stop_185", t_stop_185}, {"stop_186", t_stop_186}, {"stop_187", t_stop_187},
            {"stop_188", t_stop_188}, {"stop_189", t_stop_189}, {"stop_190", t_stop_190}, {"stop_191", t_stop_191},
            {"stop_192", t_stop_192}, {"stop_193", t_stop_193}, {"stop_194", t_stop_194}, {"stop_195", t_stop_195},
            {"stop_196", t_stop_196}, {"stop_197", t_stop_197}, {"stop_198", t_stop_198}, {"stop_199", t_stop_199},
            {"stop_200", t_stop_200}, {"stop_201", t_stop_201}, {"stop_202", t_stop_202}, {"stop_203", t_stop_203},
            {"stop_204", t_stop_204}, {"stop_205", t_stop_205}, {"stop_206", t_stop_206}, {"stop_207", t_stop_207},
            {"stop_208", t_stop_208}, {"stop_209", t_stop_209}, {"stop_210", t_stop_210}, {"stop_211", t_stop_211},
            {"stop_212", t_stop_212}, {"stop_213", t_stop_213}, {"stop_214", t_stop_214}, {"stop_215", t_stop_215},
            {"stop_216", t_stop_216}, {"stop_217", t_stop_217}, {"stop_218", t_stop_218}, {"stop_219", t_stop_219},
            {"stop_220", t_stop_220}, {"stop_221", t_stop_221}, {"stop_222", t_stop_222}, {"stop_223", t_stop_223},
            {"stop_224", t_stop_224}, {"stop_225", t_stop_225}, {"stop_226", t_stop_226}, {"stop_227", t_stop_227},
            {"stop_228", t_stop_228}, {"stop_229", t_stop_229}, {"stop_230", t_stop_230}, {"stop_231", t_stop_231},
            {"stop_232", t_stop_232}, {"stop_233", t_stop_233}, {"stop_234", t_stop_234}, {"stop_235", t_stop_235},
            {"stop_236", t_stop_236}, {"stop_237", t_stop_237}, {"stop_238", t_stop_238}, {"stop_239", t_stop_239},
            {"stop_240", t_stop_240}, {"stop_241", t_stop_241}, {"stop_242", t_stop_242}, {"stop_243", t_stop_243},
            {"stop_244", t_stop_244}, {"stop_245", t_stop_245}, {"stop_246", t_stop_246}, {"stop_247", t_stop_247},
            {"stop_248", t_stop_248}, {"stop_249", t_stop_249}, {"stop_250", t_stop_250}, {"stop_251", t_stop_251},
            {"stop_252", t_stop_252}, {"stop_253", t_stop_253}, {"stop_254", t_stop_254}, {"stop_255", t_stop_255},
            {"stop_256", t_stop_256}, {"stop_257", t_stop_257}, {"stop_258", t_stop_258}, {"stop_259", t_stop_259},
            {"stop_260", t_stop_260}, {"stop_261", t_stop_261}, {"stop_262", t_stop_262}, {"stop_263", t_stop_263},
            {"stop_264", t_stop_264}, {"stop_265", t_stop_265}, {"stop_266", t_stop_266}, {"stop_267", t_stop_267},
            {"stop_268", t_stop_268}, {"stop_269", t_stop_269}, {"stop_270", t_stop_270}, {"stop_271", t_stop_271},
            {"stop_272", t_stop_272}, {"stop_273", t_stop_273}, {"stop_274", t_stop_274}, {"stop_275", t_stop_275},
            {"stop_276", t_stop_276}, {"stop_277", t_stop_277}, {"stop_278", t_stop_278}, {"stop_279", t_stop_279},
            {"stop_280", t_stop_280}, {"stop_281", t_stop_281}, {"stop_282", t_stop_282}, {"stop_283", t_stop_283},
            {"stop_284", t_stop_284}, {"stop_285", t_stop_285}, {"stop_286", t_stop_286}, {"stop_287", t_stop_287},
            {"stop_288", t_stop_288}, {"stop_289", t_stop_289}, {"stop_290", t_stop_290}, {"stop_291", t_stop_291},
            {"stop_292", t_stop_292}, {"stop_293", t_stop_293}, {"stop_294", t_stop_294}, {"stop_295", t_stop_295},
            {"stop_296", t_stop_296}, {"stop_297", t_stop_297}, {"stop_298", t_stop_298}, {"stop_299", t_stop_299},
            {"stop_300", t_stop_300}, {"stop_301", t_stop_301}, {"stop_302", t_stop_302}, {"stop_303", t_stop_303},
            {"stop_304", t_stop_304}, {"stop_305", t_stop_305}, {"stop_306", t_stop_306}, {"stop_307", t_stop_307},
            {"stop_308", t_stop_308}, {"stop_309", t_stop_309}, {"stop_310", t_stop_310}, {"stop_311", t_stop_311},
            {"stop_312", t_stop_312}, {"stop_313", t_stop_313}, {"stop_314", t_stop_314}, {"stop_315", t_stop_315},
            {"stop_316", t_stop_316}, {"stop_317", t_stop_317}, {"stop_318", t_stop_318}, {"stop_319", t_stop_319},
            {"stop_320", t_stop_320}, {"stop_321", t_stop_321}, {"stop_322", t_stop_322}, {"stop_323", t_stop_323},
            {"stop_324", t_stop_324}, {"stop_325", t_stop_325}, {"stop_326", t_stop_326}, {"stop_327", t_stop_327},
            {"stop_328", t_stop_328}, {"stop_329", t_stop_329}, {"stop_330", t_stop_330}, {"stop_331", t_stop_331},
            {"stop_332", t_stop_332}, {"stop_333", t_stop_333}, {"stop_334", t_stop_334}, {"stop_335", t_stop_335},
            {"stop_336", t_stop_336}, {"stop_337", t_stop_337}, {"stop_338", t_stop_338}, {"stop_339", t_stop_339},
            {"stop_340", t_stop_340}, {"stop_341", t_stop_341}, {"stop_342", t_stop_342}, {"stop_343", t_stop_343},
            {"stop_344", t_stop_344}, {"stop_345", t_stop_345}, {"stop_346", t_stop_346}, {"stop_347", t_stop_347},
            {"stop_348", t_stop_348}, {"stop_349", t_stop_349}, {"stop_350", t_stop_350}, {"stop_351", t_stop_351},
            {"stop_352", t_stop_352}, {"stop_353", t_stop_353}, {"stop_354", t_stop_354}, {"stop_355", t_stop_355},
            {"stop_356", t_stop_356}, {"stop_357", t_stop_357}, {"stop_358", t_stop_358}, {"stop_359", t_stop_359}};

int main(int count, char **words) {
    return ctest_run(count, words, "stop", cases, sizeof cases / sizeof cases[0]);
}
