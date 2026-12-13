
#pragma once

#include <algorithm>
#include <cstddef>
#include <map>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace function_scope {

    class UnsupportedSource : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };

    struct Body {
        std::string name;
        std::size_t begin;
        std::size_t end;
        std::size_t line;
    };

    inline void maskRange(std::string& mask, std::size_t begin, std::size_t end)
    {
        for (auto index = begin; index < end; ++index) {
            if (mask[index] != '\n' && mask[index] != '\r') {
                mask[index] = ' ';
            }
        }
    }

    // Preserve byte positions while hiding punctuation inside comments and literals.
    inline std::string structuralText(const std::string& source)
    {
        static const std::regex directive(
            R"directive(#[ \t]*(include[ \t]+(<[^>\r\n]+>|"[^"\r\n]+")|pragma[ \t]+once)[ \t\r]*)directive");
        for (std::size_t slash = source.find('\\'); slash != std::string::npos;
            slash = source.find('\\', slash + 1)) {
            const auto next = source.find_first_not_of(" \t\v\f", slash + 1);
            if (next != std::string::npos && (source[next] == '\r' || source[next] == '\n')) {
                throw UnsupportedSource("line continuations are unsupported");
            }
        }

        if (source.find('\0') != std::string::npos) {
            throw UnsupportedSource("source is not plain text");
        }
        auto mask = source;
        std::size_t index = source.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
        maskRange(mask, 0, index);
        while (index < source.size()) {
            const auto begin = index;
            if (source.compare(index, 2, "//") == 0) {
                const auto newline = source.find('\n', index);
                index = newline == std::string::npos ? source.size() : newline;
            }
            else if (source.compare(index, 2, "/*") == 0) {
                const auto closing = source.find("*/", index + 2);
                if (closing == std::string::npos) {
                    throw UnsupportedSource("unterminated block comment");
                }
                index = closing + 2;
            }
            else if (source[index] == '"' || source[index] == '\'') {
                const auto quote = source[index++];
                if (quote == '"' && begin > 0 && source[begin - 1] == 'R') {
                    throw UnsupportedSource("raw string literals are unsupported");
                }
                while (index < source.size() && source[index] != quote &&
                    source[index] != '\n' && source[index] != '\r') {
                    index += source[index] == '\\' && index + 1 < source.size() ? 2 : 1;
                }
                if (index == source.size() || source[index] != quote) {
                    throw UnsupportedSource("unsupported or unterminated literal");
                }
                ++index;
            }
            else if (source[index] == '#') {
                const auto newline = source.find('\n', index);
                index = newline == std::string::npos ? source.size() : newline;
                if (index - begin > 8192 ||
                    !std::regex_match(source.substr(begin, index - begin), directive)) {
                    throw UnsupportedSource("preprocessor directive is unsupported");
                }
            }
            else {
                if (source.compare(index, 2, "<%") == 0 ||
                    source.compare(index, 2, "%>") == 0 ||
                    source.compare(index, 2, "%:") == 0) {
                    throw UnsupportedSource("alternate brace or directive token is unsupported");
                }
                ++index;
                continue;
            }
            maskRange(mask, begin, index);
        }
        return mask;
    }

    // Supported definitions are top-level functions with a simple built-in-type
    // signature. Encountering another kind of top-level block fails closed.
    inline std::vector<Body> findBodies(const std::string& source)
    {
        static const std::regex signature(
            R"(^\s*(?:(?:static|inline|constexpr)\s+)*(?:void|bool|char|short|int|long|float|double|unsigned)\s+([a-zA-Z_]\w*)\s*\(\s*(?:void\s*|(?:(?:bool|char|short|int|long|float|double|unsigned)\s+[a-zA-Z_]\w*\s*)(?:,\s*(?:bool|char|short|int|long|float|double|unsigned)\s+[a-zA-Z_]\w*\s*)*)?\)\s*$)");
        const auto mask = structuralText(source);
        std::vector<Body> bodies;
        std::size_t depth = 0;
        std::size_t boundary = 0;
        std::size_t line = 1;
        Body current{};
        for (std::size_t index = 0; index < mask.size(); ++index) {
            switch (mask[index]) {
            case '\n':
                ++line;
                break;
            case '{':
                if (depth++ == 0) {
                    // Bound the signature fed into the regular expression.
                    if (index - boundary > 8192) {
                        throw UnsupportedSource("top-level declaration is too long");
                    }
                    const auto prefix = mask.substr(boundary, index - boundary);
                    std::smatch match;
                    if (!std::regex_match(prefix, match, signature)) {
                        throw UnsupportedSource("unsupported top-level block or function signature");
                    }
                    current = { match[1].str(), index + 1, 0, line };
                }
                break;
            case '}':
                if (depth == 0) {
                    throw UnsupportedSource("unbalanced braces");
                }
                if (--depth == 0) {
                    current.end = index;
                    bodies.push_back(current);
                    boundary = index + 1;
                }
                break;
            case ';':
                if (depth == 0) {
                    boundary = index + 1;
                }
                break;
            }
        }
        if (depth != 0) {
            throw UnsupportedSource("unbalanced braces");
        }
        return bodies;
    }

    struct Result {
        bool inside;
        std::string detail;
    };

    inline Result compare(const std::string& before, const std::string& after,
        const std::set<std::string>& names)
    {
        const auto oldBodies = findBodies(before);
        const auto newBodies = findBodies(after);
        std::vector<Body> selectedOld;
        std::vector<Body> selectedNew;
        for (const auto& name : names) {
            const auto matches = [&name](const Body& body) { return body.name == name; };
            if (std::count_if(oldBodies.begin(), oldBodies.end(), matches) != 1 ||
                std::count_if(newBodies.begin(), newBodies.end(), matches) != 1) {
                throw UnsupportedSource("function missing or ambiguous: " + name);
            }
            selectedOld.push_back(*std::find_if(oldBodies.begin(), oldBodies.end(), matches));
            selectedNew.push_back(*std::find_if(newBodies.begin(), newBodies.end(), matches));
        }
        const auto byPosition = [](const Body& first, const Body& second) {
            return first.begin < second.begin;
            };
        std::sort(selectedOld.begin(), selectedOld.end(), byPosition);
        std::sort(selectedNew.begin(), selectedNew.end(), byPosition);

        // Compare every byte outside the permitted bodies, including signatures.
        std::size_t oldEnd = 0;
        std::size_t newEnd = 0;
        std::string detail;
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto& oldBody = selectedOld[i];
            const auto& newBody = selectedNew[i];
            if (oldBody.name != newBody.name ||
                before.compare(oldEnd, oldBody.begin - oldEnd,
                    after, newEnd, newBody.begin - newEnd) != 0) {
                return { false, "change outside authorized function bodies" };
            }
            if (before.compare(oldBody.begin, oldBody.end - oldBody.begin,
                after, newBody.begin, newBody.end - newBody.begin) != 0) {
                if (!detail.empty()) {
                    detail += ", ";
                }
                detail += newBody.name + " (after line " + std::to_string(newBody.line) + ")";
            }
            oldEnd = oldBody.end;
            newEnd = newBody.end;
        }
        if (before.compare(oldEnd, std::string::npos, after, newEnd, std::string::npos) != 0) {
            return { false, "change outside authorized function bodies" };
        }
        return { true, detail };
    }

}  // namespace function_scope
