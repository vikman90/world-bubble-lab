#ifdef _WIN32
#include <cstdio>
#include <windows.h>
#endif

#include "Application.hpp"

#include <string>

#ifdef _WIN32
namespace {

void attachParentConsoleIfNeeded() noexcept {
    const HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    const bool hasOutput =
        hOut != nullptr && hOut != INVALID_HANDLE_VALUE && GetFileType(hOut) != FILE_TYPE_UNKNOWN;
    if (!hasOutput && AttachConsole(ATTACH_PARENT_PROCESS) != 0) {
        FILE* stream = nullptr;
        freopen_s(&stream, "CONOUT$", "w", stdout);
        freopen_s(&stream, "CONOUT$", "w", stderr);
    }
}

} // namespace
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    attachParentConsoleIfNeeded();
#endif

    bool smokeTest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke-test") {
            smokeTest = true;
        }
    }

    world_bubble::app::Application app;
    return app.run(smokeTest);
}
