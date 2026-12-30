#include "lib/view/blockpage/words/blockpage_sound.h"

enum { SOUND_DIGITS = 5, SOUND_COPY_BYTES = sizeof "x2" - 1, SOUND_KEY_LEAST = sizeof "b1" - 1 };

static const char sound_signs[] = "/_.-?=&%:+,";

static bool sound_digit(char sign) {
    unsigned char letter = (unsigned char)sign;
    return letter >= '0' && letter <= '9';
}

static bool sound_copy(core_str_t end) {
    return end.len == SOUND_COPY_BYTES && end.ptr[0] == 'x' && sound_digit(end.ptr[1]) && end.ptr[1] != '0' && end.ptr[1] != '1';
}

bool blockpage_key_sound(core_str_t key) {
    size_t place = 1;
    if (key.len < SOUND_KEY_LEAST || key.len > BLOCKPAGE_KEY || key.ptr[0] != 'b' || key.ptr[1] == '0') return false;
    while (place < key.len && sound_digit(key.ptr[place])) place++;
    if (place == 1 || place > SOUND_DIGITS + 1) return false;
    return place == key.len || sound_copy((core_str_t){.ptr = key.ptr + place, .len = key.len - place});
}

static bool sound_address_sign(char given) {
    unsigned char letter = (unsigned char)given;
    for (const char *sign = sound_signs; *sign != '\0'; sign++) {
        if (given == *sign) return true;
    }
    return sound_digit(given) || (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

bool blockpage_address_sound(core_str_t address) {
    if (address.len == 0 || address.len > BLOCKPAGE_ADDRESS_BYTES || address.ptr[0] != '/') return false;
    if (address.len > 1 && address.ptr[1] == '/') return false;
    for (size_t place = 0; place < address.len; place++) {
        if (!sound_address_sign(address.ptr[place])) return false;
    }
    return true;
}

static const char *const sound_icons[] = {
    "accountCircle", "add", "arrowBack", "arrowForward", "attachFile", "calendarToday", "call", "camera", "check",
    "close", "delete", "download", "edit", "event", "error", "fastForward", "favorite", "favoriteOff", "folder", "help",
    "home", "info", "localBar", "locationOn", "lock", "lockOpen", "mail", "menu", "moreVert", "moreHoriz",
    "notificationsOff", "notifications", "pause", "payment", "person", "phone", "photo", "play", "print", "refresh", "rewind", "search",
    "send", "settings", "share", "shoppingCart", "skipNext", "skipPrevious", "star", "starHalf", "starOff", "stop",
    "upload", "visibility", "visibilityOff", "volumeDown", "volumeMute", "volumeOff", "volumeUp", "warning",
};

bool blockpage_icon_known(core_str_t icon) {
    for (size_t index = 0; index < sizeof sound_icons / sizeof *sound_icons; index++) {
        if (core_str_eq(icon, core_str_from_cstr(sound_icons[index]))) return true;
    }
    return false;
}
