#include "words.h"
#include <cstdlib>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace vv {

Lang lang = Lang::English;

bool readLang(const std::string& code, Lang& out) {
    const std::string two = code.substr(0, 2);
    if (code.size() > 2 && code[2] != '-' && code[2] != '_') return false;
    if (two == "pt") out = Lang::Portuguese;
    else if (two == "en") out = Lang::English;
    else return false;
    return true;
}
Lang systemLang() {
#ifdef _WIN32
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_PORTUGUESE ? Lang::Portuguese : Lang::English;
#else
    for (const char* name : {"LC_ALL", "LC_MESSAGES", "LANG"})
        if (const char* set = std::getenv(name); set && *set) {
            Lang l = Lang::English;
            readLang(set, l);
            return l;
        }
    return Lang::English;
#endif
}

}  // namespace vv
