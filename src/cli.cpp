#include "cli.hpp"
#include "installer.hpp"
#include "version.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <unistd.h>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <vector>
#endif

namespace {

std::filesystem::path executablePath()
{
    std::error_code error;
#ifdef __APPLE__
    std::vector<char> buffer(1024);
    auto size = static_cast<std::uint32_t>(buffer.size());
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
        buffer.resize(size);
        if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
            return {};
        }
    }
    return std::filesystem::canonical(buffer.data(), error);
#else
    return std::filesystem::canonical("/proc/self/exe", error);
#endif
}

void printHelp()
{
    std::fputs(
        "Usage: brick-breaker [option]\n"
        "\n"
        "Without an option, launch the game.\n"
        "  --help       Show this help.\n"
        "  --version    Print the game version.\n"
        "  --update     Check for a newer release and ask before installing it.\n"
        "  --uninstall  Remove this installation and its managed PATH entries.\n"
        "\n"
        "Controls: arrows or A/D to move, Space to serve, P or Esc to pause,\n"
        "R to restart from pause or an end screen, Enter for the menu, Q to quit.\n",
        stdout);
}

} // namespace

int runCommand(int argc, char* argv[])
{
    const std::string_view option = argv[1];
    if (argc == 2 && option == "--help") {
        printHelp();
        return 0;
    }
    if (argc == 2 && (option == "--version" || option == "--verison")) {
        std::printf("brick-breaker %s\n", brickBreakerVersion);
        return 0;
    }
    if (argc != 2 || (option != "--update" && option != "--uninstall")) {
        std::fputs("Usage: brick-breaker [--help | --version | --update | --uninstall]\n", stderr);
        return 2;
    }

    const auto executable = executablePath();
    if (executable.filename() != "brick-breaker") {
        std::fputs("Could not locate the installed brick-breaker executable.\n", stderr);
        return 1;
    }

    // Pass arguments directly so paths and options are never interpreted as shell code.
    execl("/bin/sh", "sh", "-c", brickBreakerInstaller, "brick-breaker",
          argv[1], brickBreakerVersion, executable.c_str(), static_cast<char*>(nullptr));
    std::perror("brick-breaker");
    return 1;
}
