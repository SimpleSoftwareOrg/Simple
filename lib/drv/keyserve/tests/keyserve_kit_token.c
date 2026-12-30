#include "lib/drv/keyserve/tests/keyserve_kit.h"

#include <string.h>

enum { EXPONENT_BYTES = 3, KEY_AGE_S = 100 };

static const uint8_t MODULUS[] = {
    0xb1, 0xbc, 0xd3, 0x72, 0x3e, 0x94, 0x02, 0xb2, 0x7c, 0x26, 0x6f, 0x7b, 0x56, 0xda, 0x94, 0xa2,
    0x19, 0x56, 0xf0, 0xd6, 0xf3, 0x6f, 0x7e, 0x13, 0x12, 0x88, 0xf9, 0xe1, 0xc8, 0x11, 0x14, 0xaa,
    0x1b, 0x48, 0xd1, 0xb8, 0x07, 0x2a, 0x55, 0xe6, 0xb7, 0x7f, 0x1c, 0xb7, 0xc2, 0xe8, 0xdb, 0xbd,
    0x7b, 0x83, 0x8c, 0x9d, 0xc4, 0x39, 0x9b, 0xf7, 0x3c, 0xce, 0xb3, 0xe6, 0xb3, 0xac, 0xfa, 0x2a,
    0xfa, 0xe6, 0x69, 0x48, 0x03, 0x56, 0xd5, 0x24, 0x17, 0x78, 0x16, 0x23, 0x9e, 0xcb, 0xe2, 0x21,
    0x9d, 0x1a, 0xdd, 0x44, 0x21, 0xa8, 0x52, 0x72, 0xf8, 0x68, 0x81, 0xd0, 0xff, 0xb8, 0x71, 0xa3,
    0x59, 0xd9, 0x4b, 0x8c, 0x3a, 0xa8, 0x81, 0x6a, 0xfc, 0x25, 0x8b, 0x25, 0x0b, 0xff, 0xd4, 0xad,
    0x98, 0xd0, 0x09, 0xad, 0x38, 0xdb, 0x47, 0xc9, 0x8d, 0x01, 0x6c, 0x8f, 0xe8, 0xc4, 0x30, 0xc3,
    0x73, 0xaf, 0x66, 0x73, 0x16, 0x5c, 0x93, 0xa5, 0xd6, 0xe0, 0xa9, 0xd0, 0x67, 0xc9, 0xd6, 0x62,
    0x41, 0xae, 0xde, 0xb0, 0x1c, 0xe2, 0xd3, 0xf0, 0x3f, 0x20, 0x05, 0x48, 0x70, 0x85, 0x11, 0x82,
    0xb6, 0x4d, 0xf3, 0x90, 0x59, 0xdf, 0x6f, 0xb2, 0xe7, 0xf2, 0x42, 0x81, 0x73, 0x0e, 0x28, 0x16,
    0xe4, 0x1c, 0xf9, 0xbe, 0xb1, 0x17, 0xef, 0x3f, 0xaf, 0xa2, 0x1a, 0xd2, 0xf4, 0xa9, 0x62, 0xe0,
    0x21, 0x36, 0x0c, 0xd3, 0x2c, 0x6a, 0xbf, 0x55, 0xd5, 0x44, 0xb7, 0x58, 0x9d, 0x8b, 0x14, 0x35,
    0x23, 0x0e, 0xfc, 0x12, 0xb8, 0x5d, 0xee, 0xad, 0x47, 0x44, 0x97, 0x39, 0x37, 0x62, 0x31, 0xe7,
    0x8a, 0x73, 0x8c, 0xf1, 0xc9, 0xf4, 0x73, 0x88, 0x5d, 0xa2, 0x51, 0xc5, 0x69, 0x51, 0x97, 0x6c,
    0x38, 0xad, 0x97, 0x8d, 0x22, 0x5f, 0xcc, 0x4b, 0x9a, 0xb1, 0x2f, 0xcc, 0x7e, 0x05, 0xf9, 0x97,
};

const char keyserve_kit_owner_token[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVlMmQ5YjQxIn0.eyJhdWQiOlsiYzNkNGU1ZjYwNzE4MjkzYTRiNWM2ZDdlOGY5MGExYjIiXSwiZW1haWwiOiJhbmFA"
    "ZXhhbXBsZS5jb20iLCJleHAiOjE3NjUwMDM2MDAsImlhdCI6MTc2NTAwMDAwMCwibmJmIjoxNzY1MDAwMDAwLCJpc3MiOiJodHRwczovL2tleXMtdGVhbS5l"
    "eGFtcGxlLmNvbSJ9.hHAsqWAsp7V2WZkdAvAVYnjhsCHPzD5vmxgTwSbBIycv3kPVOIUXy85LUwpd7FY2eVQYtzDSsld7zBFNRA2u9vO5MBuV5fVLr9djVVl"
    "ouzy9ACw3mPmIlEAliP7WMuTV1AUTlUVQox_AlA1faWOHX7H7ItrQhtDZcOvdYtmQ4Kvlc2NSmHfcbzCpJ6rdVD-bXh4o9-fBzxbtAMr2XR1Mb-aAtGzhoPJ"
    "o4xUDPnExDHzbUXUAVpZV6IEx_5o7-c6rIDJkJ92nY0axPu_Jfd_oXNxLr5FLoc0rGemWAOX-98Etn-pVNpFeLKyRcoRWKCKwwLtH0j_LR5-yUr2G27xwjw";

const char keyserve_kit_second_token[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVlMmQ5YjQxIn0.eyJhdWQiOlsiYzNkNGU1ZjYwNzE4MjkzYTRiNWM2ZDdlOGY5MGExYjIiXSwiZW1haWwiOiJib3Jp"
    "c0BleGFtcGxlLmNvbSIsImV4cCI6MTc2NTAwMzYwMCwiaWF0IjoxNzY1MDAwMDAwLCJuYmYiOjE3NjUwMDAwMDAsImlzcyI6Imh0dHBzOi8va2V5cy10ZWFt"
    "LmV4YW1wbGUuY29tIn0.VopkA21MrSm7xTok-l1ZwDQ9yygqpHmlzJsbHIRAJ_YTxQw-4kxMBKViCtenYm1DE86C1PP5uB7rbOelguB7Z6xvZ6JFM-ZI0C7c"
    "tU-Rv2_VCZRnyoiJZRC1Bif7fx5o31b9udvpRI1euGn1beyBZstLAY0w_CCd0hsWLtx_YRvVvyeJsd1-yQU5PWGTAqWZAnfqUdUXuZ_I8FCE_erdgQGTC3Q6"
    "MqcBRTBP7Zfcr7XjSIskSSrdQ4Kz79TP3m9pxhpTiEz_HekeSXoDK4tYju6SXaVKwOJK9GD8P31OwuHCNYD9Uaau0VxfvFROfvjl--L4ZHxLn4jG1_j6xkv8"
    "jw";

const char keyserve_kit_guest_token[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVlMmQ5YjQxIn0.eyJhdWQiOlsiYzNkNGU1ZjYwNzE4MjkzYTRiNWM2ZDdlOGY5MGExYjIiXSwiZW1haWwiOiJndWVz"
    "dEBleGFtcGxlLmNvbSIsImV4cCI6MTc2NTAwMzYwMCwiaWF0IjoxNzY1MDAwMDAwLCJuYmYiOjE3NjUwMDAwMDAsImlzcyI6Imh0dHBzOi8va2V5cy10ZWFt"
    "LmV4YW1wbGUuY29tIn0.F1ep0bo37yMIuYvQF-p8J5G7aFkR5S1LvYh1RdpEdYOauw5rFrJqsID3xS3TG5fKlktAfNtuCqL-zKgigm_EUXZ57FIPXfv00209"
    "YXMNSw5qlr29pcvOYn4m69CrFPtekX73-v1EDIC1Gxffhg4EFVrNQgve1K5dcYFg3cOJ40xEtc7rUCQejW5jKazo5HXEqXzo7bsm80UityfiY0qC6MxxH1WK"
    "1OOyPEc451EY_NB3hnC7eNIUxdTJ6hCqrdqbhJUBC8IBBq6y0PPen3gqdM397SA8ElVySUdnb3vWOz5zf4HrWzi_qVelaMRmucvj9UZmEYwU8XnZaeZ-aEuS"
    "dA";

const char keyserve_kit_other_page_token[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVlMmQ5YjQxIn0.eyJhdWQiOlsiMGYxZTJkM2M0YjVhNjk3ODg3OTZhNWI0YzNkMmUxZjAiXSwiZW1haWwiOiJhbmFA"
    "ZXhhbXBsZS5jb20iLCJleHAiOjE3NjUwMDM2MDAsImlhdCI6MTc2NTAwMDAwMCwibmJmIjoxNzY1MDAwMDAwLCJpc3MiOiJodHRwczovL2tleXMtdGVhbS5l"
    "eGFtcGxlLmNvbSJ9.hO9H0HZgJKFIxatXFudafDXBo1yrkBJfSddoRRKpkqaUQWoD_aTWJiofUeVSUwAD9f8DRE7YaqI1Fvy-wV0oi_AIC_Sg_mhwlTpGGjT"
    "5q6tEzi6fIL6wsgIFld74n3dPHUsdvd_80y14SCV328GLBbCtxSy-0AyhQtmx-MgVib5nQ0ZIaDhqNhyJABwnjerwFXJEu9HIyQHWGaUBwlknBqmKnmL05IH"
    "fxFjo6ZQlX0TUDr0710WK4CM9l35-RG2u3lUYgibzwoZf3bE5f5jCdB5RfJ6tgcrt9V5KxNW5w1cT3Hng3J-aEb5cfJUsRpPqGa-NyjzxswShkZiDRa8pPQ";

const char keyserve_kit_service_token[] =
    "eyJhbGciOiJSUzI1NiIsImtpZCI6IjVlMmQ5YjQxIn0.eyJhdWQiOlsiYzNkNGU1ZjYwNzE4MjkzYTRiNWM2ZDdlOGY5MGExYjIiXSwiY29tbW9uX25hbWUi"
    "OiIwYTFiMmMzZDRlNWYuYWNjZXNzIiwiZXhwIjoxNzY1MDAzNjAwLCJpYXQiOjE3NjUwMDAwMDAsIm5iZiI6MTc2NTAwMDAwMCwiaXNzIjoiaHR0cHM6Ly9r"
    "ZXlzLXRlYW0uZXhhbXBsZS5jb20ifQ.PTiMWQtCFApX9nFzCHkafwOAL5g1h8OT5_iovLKa42VYSqn-xyFPg17MP9vn0LPPzGkwbpt82t92si0OE6zMxyWvh"
    "SWwKcHTPwMdQUlj02R2RMzto_maz50ZEVQZmXnCuaYuG8QqTzqWFyE8v6kVF2NJalP1lhiCH0gjcyF4gmFlhFmL8_os3y8mS2ENp6KxqcKaxK26PlokDmUMI"
    "VRyY4ldnay-om_Sgjz8zoohoi8Rn25sFreLiUb-V7Orr33nJECDGQb67p9CHE0NI2t0OgsRxCVL9tFeskvKyXvE7AA5FBw-H0-lv--RWmnjzt63pjrqkNxII"
    "Mr1ioaXAeji8g";

const char keyserve_kit_origin[] = "https://keys.example.com";
const char keyserve_kit_address[] = "https://keys.example.com/keys";

static const char ISSUER[] = "https://keys-team.example.com";
static const char ISSUER_HOST[] = "keys-team.example.com";
static const char AUDIENCE[] = "c3d4e5f60718293a4b5c6d7e8f90a1b2";
static const char KID[] = "5e2d9b41";
static const uint8_t EXPONENT[EXPONENT_BYTES] = {0x01, 0x00, 0x01};

static signin_store keys;

signin_store *keyserve_kit_keys(void) {
    keyset_key_t *record = &keys.store.key[0];
    if (keys.issuer_bytes != 0) return &keys;
    memcpy(keys.issuer, ISSUER_HOST, sizeof ISSUER_HOST - 1u);
    keys.issuer_bytes = sizeof ISSUER_HOST - 1u;
    memcpy(record->kid, KID, sizeof KID - 1u);
    record->kid_len = sizeof KID - 1u;
    rs256_bytes_t modulus_bytes = {MODULUS, sizeof MODULUS};
    rs256_bytes_t exponent_bytes = {EXPONENT, EXPONENT_BYTES};
    keys.store.n_keys = rs256_key_set(&record->key, modulus_bytes, exponent_bytes) == RS256_OK ? 1u : 0u;
    keys.store.fetched_utc = KEYSERVE_KIT_NBF;
    keys.age_known = 1;
    keys.age_s = KEY_AGE_S;
    return &keys;
}

webhead_site keyserve_kit_site(void) {
    return (webhead_site){.origin = core_str_from_cstr(keyserve_kit_origin),
                          .token = {.issuer = core_str_from_cstr(ISSUER), .audience = core_str_from_cstr(AUDIENCE)}};
}
