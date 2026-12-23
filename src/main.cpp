#include "stretchctl/app.hpp"
#include "stretchctl/app_paths.hpp"
#include "stretchctl/display_backend.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    stretchctl::AppPaths paths;
    auto backend = stretchctl::create_win32_display_backend();
    stretchctl::Application app(std::move(paths), *backend);
    return app.run(argc, argv);
}
