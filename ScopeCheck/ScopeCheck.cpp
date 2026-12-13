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
#include <set>
#include "FunctionScope.h"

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

std::set<fs::path> readAllowedPaths(const fs::path& listPath)
{
    std::ifstream input(listPath, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Could not open the allowlist.");
    }

    std::set<fs::path> allowedPaths;
    std::string line;
    bool firstLine = true;

    while (std::getline(input, line)) {
        // 메모장에서 UTF-8 BOM을 붙여 저장한 경우도 처리한다.
        if (firstLine && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
            line.erase(0, 3);
        }
        firstLine = false;

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }

        const fs::path path{ std::u8string(line.begin(), line.end()) };
        const auto extension = path.extension();
        if (path.has_root_path() ||
            std::find(path.begin(), path.end(), fs::path("..")) != path.end() ||
            (extension != ".cpp" && extension != ".h")) {
            throw std::runtime_error(
                "Allowlist entries must be relative .cpp or .h paths.");
        }

        allowedPaths.insert(path.lexically_normal());
    }

    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Could not read the allowlist.");
    }

    return allowedPaths;
}

void printChange(const char* type, const fs::path& file,
    const std::set<fs::path>& allowedPaths)
{
    const bool isAllowed = allowedPaths.count(file.lexically_normal()) != 0;
    const auto path = file.generic_u8string();

    std::cout << type << '\t'
        << (isAllowed ? "IN_SCOPE" : "OUT_OF_SCOPE") << '\t'
        << std::string(path.begin(), path.end()) << '\n';
}

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 4) {
        std::cerr << "Usage: ScopeCheck <before-dir> <after-dir> <allowlist.txt>\n";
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
        const auto allowedPaths = readAllowedPaths(argv[3]);
        const fs::path beforeRoot = argv[1];
        const fs::path afterRoot = argv[2];
        const auto beforeFiles = collectSourceFiles(beforeRoot);
        const auto afterFiles = collectSourceFiles(afterRoot);

        bool changed = false;

        for (const auto& file : beforeFiles) {
            if (!std::binary_search(afterFiles.begin(), afterFiles.end(), file)) {
                printChange("DELETED", file, allowedPaths);
                changed = true;
            }
            else if (!sameContent(beforeRoot / file, afterRoot / file)) {
                printChange("MODIFIED", file, allowedPaths);
                changed = true;
            }
        }

        for (const auto& file : afterFiles) {
            if (!std::binary_search(beforeFiles.begin(), beforeFiles.end(), file)) {
                printChange("ADDED", file, allowedPaths);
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