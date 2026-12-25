#include "settings.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
#endif

namespace vv {

#ifdef __EMSCRIPTEN__
EM_JS(void, pageKeep, (const char* name, double value), { Module.keep(UTF8ToString(name), value); });
double kept(const char*, double otherwise) { return otherwise; }  // the page hands them over, see vv_settings
void keep(const char* name, double value) { pageKeep(name, value); }
#else
// %LOCALAPPDATA%\Vila Verde 3D Render\settings.txt, or ~/.config/vila-verde-3d-render/settings.txt
static FILE* open(bool write) {
#ifdef _WIN32
    const wchar_t* home = _wgetenv(L"LOCALAPPDATA");
    if (!home || !*home) return nullptr;
    const std::wstring folder = std::wstring(home) + L"\\Vila Verde 3D Render";
    if (write) _wmkdir(folder.c_str());
    return _wfopen((folder + L"\\settings.txt").c_str(), write ? L"w" : L"r");
#else
    const char *own = std::getenv("XDG_CONFIG_HOME"), *home = std::getenv("HOME");
    if (!(own && *own) && !(home && *home)) return nullptr;
    const std::string all = own && *own ? own : std::string(home) + "/.config", folder = all + "/vila-verde-3d-render";
    if (write) {
        mkdir(all.c_str(), 0755);
        mkdir(folder.c_str(), 0755);
    }
    return std::fopen((folder + "/settings.txt").c_str(), write ? "w" : "r");
#endif
}
static std::map<std::string, double>& all() {
    static std::map<std::string, double> values = [] {
        std::map<std::string, double> v;
        if (FILE* f = open(false)) {
            char line[128], name[33];
            double value;
            while (std::fgets(line, sizeof line, f))
                if (std::sscanf(line, "%32s %lf", name, &value) == 2) v[name] = value;
            std::fclose(f);
        }
        return v;
    }();
    return values;
}
double kept(const char* name, double otherwise) {
    const auto at = all().find(name);
    return at == all().end() ? otherwise : at->second;
}
void keep(const char* name, double value) {  // where nothing can be written, it holds until the window is closed
    all()[name] = value;
    if (FILE* f = open(true)) {
        for (auto& [n, v] : all()) std::fprintf(f, "%s %g\n", n.c_str(), v);
        std::fclose(f);
    }
}
#endif

}  // namespace vv
