#include <filesystem>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

bool isDirectory(const fs::path& path)
{
    std::error_code error;
    return fs::is_directory(path, error) && !error;
}

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 3) {
        std::cerr << "Usage: ScopeCheck <before-dir> <after-dir>\n";
        return 2;
    }

    if (!isDirectory(argv[1])) {
        std::cerr << "ERROR: Before path must be an existing directory.\n";
        return 2;
    }

    if (!isDirectory(argv[2])) {
        std::cerr << "ERROR: After path must be an existing directory.\n";
        return 2;
    }

    std::cout << "Both directories are valid.\n";
    return 0;
}