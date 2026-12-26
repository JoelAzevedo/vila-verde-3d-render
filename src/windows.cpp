// Windows only: the data files that travel inside a standalone .exe, and messages for people who started the program
// with a double click and see no console.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <timeapi.h>

#include <cstdio>
#include <cstdlib>
#include <string>

extern "C" {  // laptops with two graphics cards should take the fast one
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;
}

namespace vv {

#ifdef VV_STANDALONE
static std::string resource(int id) {
    const HRSRC r = FindResourceA(nullptr, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(10));  // 10: raw data
    const HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    const void* p = g ? LockResource(g) : nullptr;
    return p ? std::string(static_cast<const char*>(p), SizeofResource(nullptr, r)) : std::string();
}
bool packedFile(const std::string& name, std::string* out) {
    static const std::string index = "\n" + resource(100);  // lines of number and name, written by windows.cmake
    for (size_t a = 0; (a = index.find('\n', a)) != std::string::npos;) {
        const size_t gap = index.find(' ', ++a), end = index.find('\n', a);
        if (gap == std::string::npos || end == std::string::npos) break;
        if (index.compare(gap + 1, end - gap - 1, name) != 0) continue;
        if (out) *out = resource(std::atoi(index.c_str() + a));
        return true;
    }
    return false;
}
#else
bool packedFile(const std::string&, std::string*) { return false; }
#endif

// A program with windows has no text output of its own. It borrows that of the prompt it was started from.
void useConsole() {
    const HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    if (!std::freopen("CONOUT$", "w", stdout) || !std::freopen("CONOUT$", "w", stderr)) return;
}
void complain(const std::string& text) {
    std::fprintf(stderr, "%s\n", text.c_str());
    if (!GetConsoleWindow()) MessageBoxA(nullptr, text.c_str(), "Vila Verde 3D render", MB_OK | MB_ICONERROR);
}

// Sleep() alone is coarse: it may take 15 thousandths of a second longer. Windows 10 has had a finer clock since 2018;
// before that, the system can be asked to look at its own more often.
void rest(double seconds) {
    if (!(seconds > 0)) return;
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#endif
    static const HANDLE clock =
        CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    LARGE_INTEGER t;
    t.QuadPart = -LONGLONG(seconds * 1e7);
    if (clock && SetWaitableTimer(clock, &t, 0, nullptr, nullptr, FALSE)) {
        WaitForSingleObject(clock, 1000);
        return;
    }
    static const bool finer = timeBeginPeriod(1) == TIMERR_NOERROR;
    Sleep(DWORD(seconds * 1000 + (finer ? .5 : 0)));
}

}  // namespace vv
#endif
