// English and Portuguese. Both texts stand side by side wherever the program writes something on the screen.
#pragma once
#include <string>

namespace vv {

enum class Lang { English, Portuguese };
extern Lang lang;  // chosen before the town is loaded

inline const char* tr(const char* english, const char* portuguese) {
    return lang == Lang::Portuguese ? portuguese : english;
}
bool readLang(const std::string& code, Lang& out);  // "en", "pt", "pt-PT"
Lang systemLang();                                  // what the computer itself is set to

}  // namespace vv
