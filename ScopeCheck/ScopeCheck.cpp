#include <filesystem>
#include <iostream>
#include <system_error>
#include <algorithm>
#include <exception>
#include <string>
#include <vector>

namespace fs = std::filesystem;

bool isDirectory(const fs::path& path)
{
    std::error_code error;
    return fs::is_directory(path, error) && !error;
}
std::vector<fs::path> collectSourceFiles(const fs::path& root)
{
    std::vector<fs::path> files;

    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (!fs::is_regular_file(entry.symlink_status())) {
            continue;
        }

        const auto extension = entry.path().extension();
        if (extension == ".cpp" || extension == ".h") {
            files.push_back(entry.path().lexically_relative(root));
        }
    }

    std::sort(files.begin(), files.end());
    return files;
}

void printSourceFiles(const char* label, const std::vector<fs::path>& files)
{
    std::cout << label << '\n';

    for (const auto& file : files) {
        const auto path = file.generic_u8string();
        std::cout << "  " << std::string(path.begin(), path.end()) << '\n';
    }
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

    try {
        const auto beforeFiles = collectSourceFiles(argv[1]);
        const auto afterFiles = collectSourceFiles(argv[2]);

        printSourceFiles("Before:", beforeFiles);
        printSourceFiles("After:", afterFiles);
    }
    catch (const std::exception& error) {
        std::cerr << "ERROR: Could not list source files: "
            << error.what() << '\n';
        return 2;
    }

    return 0;
}