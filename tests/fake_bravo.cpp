// Test stand-in for the Bravo runtime (bravo.exe). Only the tests use it:
// test_ui points BRAVO_RUNTIME at this executable to drive Run and Stop without
// opening a real game window.
//
// Usage: fake_bravo <script path>
// The script text decides what the "runtime" does:
//   contains "fail-parse"   -> syntax error at 3:9 on stderr, exit 1
//   contains "fail-runtime" -> draw() error at 2:5 on stderr, exit 1
//   contains "exit-ok"      -> prints a game line on stdout, exit 0
//   anything else           -> prints game lines on stdout and stays "open"
//                              (like a game window) until it is stopped

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {
void sleepMs(int ms) {
#ifdef _WIN32
    Sleep(static_cast<DWORD>(ms));
#else
    usleep(ms * 1000);
#endif
}
} // namespace

int main(int argc, char **argv) {
    const std::string script = argc > 1 ? argv[1] : "";
    std::ifstream file(script, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    const std::string text = buffer.str();

    if (text.find("fail-parse") != std::string::npos) {
        std::fprintf(stderr,
                     "Bravo: %s:3:9 - oczekiwano nazwy zmiennej po let\n",
                     script.c_str());
        std::fflush(stderr);
        return 1;
    }
    if (text.find("fail-runtime") != std::string::npos) {
        std::fprintf(stderr,
                     "Bravo: blad wykonania w draw(): %s:2:5 \xE2\x80\x94 "
                     "nieznana funkcja \"paly\"\n",
                     script.c_str());
        std::fflush(stderr);
        return 1;
    }
    if (text.find("exit-ok") != std::string::npos) {
        std::printf("Bravo: gra \"%s\"\n", script.c_str());
        std::fflush(stdout);
        return 0;
    }

    // Like a game window: say what is running and stay alive until stopped.
    std::printf("Bravo: gra \"%s\"\n", script.c_str());
    std::printf("hello from fake bravo\n");
    std::fflush(stdout);
    for (;;) sleepMs(50);
    return 0;
}
