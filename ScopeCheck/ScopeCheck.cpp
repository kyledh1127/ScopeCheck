#include <filesystem>
#include <iostream>
#include <system_error>
#include <algorithm>
#include <exception>
#include <string>
#include <vector>
#include <array>
#include <fstream>
#include <stdexcept>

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

bool sameContent(const fs::path& before, const fs::path& after)
{
    std::ifstream left(before, std::ios::binary);
    std::ifstream right(after, std::ios::binary);

    if (!left || !right) {
        throw std::runtime_error("Could not open files for comparison.");
    }

    std::array<char, 4096> leftBuffer{};
    std::array<char, 4096> rightBuffer{};

    while (true) {
        left.read(leftBuffer.data(), leftBuffer.size());
        right.read(rightBuffer.data(), rightBuffer.size());

        if (left.bad() || right.bad() ||
            (left.fail() && !left.eof()) || (right.fail() && !right.eof())) {
            throw std::runtime_error("Could not read files for comparison.");
        }

        const auto count = left.gcount();
        if (count != right.gcount() ||
            !std::equal(leftBuffer.begin(), leftBuffer.begin() + count,
                rightBuffer.begin())) {
            return false;
        }

        if (left.eof() && right.eof()) {
            return true;
        }
    }
}

void printChange(const char* type, const fs::path& file)
{
    const auto path = file.generic_u8string();
    std::cout << type << '\t' << std::string(path.begin(), path.end()) << '\n';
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
        const fs::path beforeRoot = argv[1];
        const fs::path afterRoot = argv[2];
        const auto beforeFiles = collectSourceFiles(beforeRoot);
        const auto afterFiles = collectSourceFiles(afterRoot);

        bool changed = false;

        for (const auto& file : beforeFiles) {
            if (!std::binary_search(afterFiles.begin(), afterFiles.end(), file)) {
                printChange("DELETED", file);
                changed = true;
            }
            else if (!sameContent(beforeRoot / file, afterRoot / file)) {
                printChange("MODIFIED", file);
                changed = true;
            }
        }

        for (const auto& file : afterFiles) {
            if (!std::binary_search(beforeFiles.begin(), beforeFiles.end(), file)) {
                printChange("ADDED", file);
                changed = true;
            }
        }

        if (!changed) {
            std::cout << "NO_CHANGES\n";
        }
    }
    catch (const std::exception& error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 2;
    }

    return 0;
}