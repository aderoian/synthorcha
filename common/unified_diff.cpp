#include "unified_diff.h"

#include <algorithm>
#include <cctype>
#include <numeric>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace synthorcha {
namespace {

std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> lines;
    if (text.empty()) {
        return lines;
    }
    std::string cur;
    for (char c : text) {
        if (c == '\n') {
            while (!cur.empty() && cur.back() == '\r') {
                cur.pop_back();
            }
            lines.push_back(std::move(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    while (!cur.empty() && cur.back() == '\r') {
        cur.pop_back();
    }
    if (!cur.empty()) {
        lines.push_back(std::move(cur));
    }
    return lines;
}

bool starts_with(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

void trim_in_place(std::string &s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
}

struct ParsedHunk {
    int old_start = 0;
    int old_count = 0;
    int new_start = 0;
    int new_count = 0;
    std::vector<std::string> old_lines;
    std::vector<std::string> new_lines;
};

bool parse_int(std::string_view &s, int &out) {
    if (s.empty() || !std::isdigit(static_cast<unsigned char>(s[0]))) {
        return false;
    }
    long v = 0;
    while (!s.empty() && std::isdigit(static_cast<unsigned char>(s[0]))) {
        v = v * 10 + (s[0] - '0');
        s.remove_prefix(1);
    }
    out = static_cast<int>(v);
    return true;
}

// Parse @@ -a,b +c,d @@  (counts optional, default 1; b or d may be 0)
bool parse_hunk_header(std::string_view line, ParsedHunk &h, std::string &error_out) {
    if (!starts_with(line, "@@")) {
        error_out = "Expected hunk header starting with @@.";
        return false;
    }
    line.remove_prefix(2);
    while (!line.empty() && line.front() == ' ') {
        line.remove_prefix(1);
    }
    if (line.empty() || line.front() != '-') {
        error_out = "Malformed hunk header (missing '-').";
        return false;
    }
    line.remove_prefix(1);
    int old_s = 0;
    int old_c = 1;
    int new_s = 0;
    int new_c = 1;
    if (!parse_int(line, old_s)) {
        error_out = "Malformed hunk header (old start).";
        return false;
    }
    if (!line.empty() && line.front() == ',') {
        line.remove_prefix(1);
        if (!parse_int(line, old_c)) {
            error_out = "Malformed hunk header (old count).";
            return false;
        }
    }
    while (!line.empty() && line.front() == ' ') {
        line.remove_prefix(1);
    }
    if (line.empty() || line.front() != '+') {
        error_out = "Malformed hunk header (missing '+').";
        return false;
    }
    line.remove_prefix(1);
    if (!parse_int(line, new_s)) {
        error_out = "Malformed hunk header (new start).";
        return false;
    }
    if (!line.empty() && line.front() == ',') {
        line.remove_prefix(1);
        if (!parse_int(line, new_c)) {
            error_out = "Malformed hunk header (new count).";
            return false;
        }
    }
    while (!line.empty() && line.front() == ' ') {
        line.remove_prefix(1);
    }
    if (!starts_with(line, "@@")) {
        error_out = "Malformed hunk header (missing closing @@).";
        return false;
    }
    h.old_start = old_s;
    h.old_count = old_c;
    h.new_start = new_s;
    h.new_count = new_c;
    return true;
}

bool parse_hunk_body(const std::vector<std::string> &lines, size_t &idx, ParsedHunk &h, std::string &error_out) {
    while (idx < lines.size()) {
        const std::string &line = lines[idx];
        if (starts_with(line, "@@")) {
            break;
        }
        if (starts_with(line, "--- ")) {
            break;
        }
        if (starts_with(line, "diff --git")) {
            break;
        }
        if (line.empty()) {
            // Some diffs separate hunks with blank lines; stop if next is @@
            ++idx;
            continue;
        }
        char tag = line[0];
        if (tag == '\\') {
            // \ No newline at end of file — ignore for line lists; handled globally
            ++idx;
            continue;
        }
        if (tag != ' ' && tag != '+' && tag != '-') {
            error_out = "Malformed hunk line (expected ' ', '+', '-', or '\\'): " + line.substr(0, 40);
            return false;
        }
        std::string rest = line.size() > 1 ? line.substr(1) : std::string();
        if (tag == ' ') {
            h.old_lines.push_back(rest);
            h.new_lines.push_back(rest);
        } else if (tag == '-') {
            h.old_lines.push_back(rest);
        } else {
            h.new_lines.push_back(rest);
        }
        ++idx;
    }
    const size_t body_old = h.old_lines.size();
    const size_t body_new = h.new_lines.size();
    if (static_cast<int>(body_old) != h.old_count || static_cast<int>(body_new) != h.new_count) {
        std::ostringstream oss;
        oss << "Hunk header counts do not match body (header old=" << h.old_count << " new=" << h.new_count
            << ", body old=" << body_old << " new=" << body_new << ").";
        error_out = oss.str();
        return false;
    }
    return true;
}

bool lines_match(const std::vector<std::string> &file, size_t start_idx, const std::vector<std::string> &expected,
                 std::string &error_out) {
    if (start_idx + expected.size() > file.size()) {
        error_out = "Context mismatch: expected " + std::to_string(expected.size()) + " line(s) at offset " +
                    std::to_string(start_idx) + ", but file is too short.";
        return false;
    }
    for (size_t i = 0; i < expected.size(); ++i) {
        if (file[start_idx + i] != expected[i]) {
            error_out = "Context mismatch at file line " + std::to_string(start_idx + i + 1) + " (expected \"" +
                        expected[i].substr(0, 60) + "\", got \"" + file[start_idx + i].substr(0, 60) + "\").";
            return false;
        }
    }
    return true;
}

void apply_one_hunk(std::vector<std::string> &file, const ParsedHunk &h, std::string &error_out) {
    error_out.clear();
    if (h.old_count == 0) {
        // Pure insertion
        size_t insert_at;
        if (h.old_start == 0) {
            insert_at = 0;
        } else {
            insert_at = static_cast<size_t>(h.old_start - 1);
        }
        if (insert_at > file.size()) {
            error_out = "Insertion index " + std::to_string(insert_at) + " is past end of file (" +
                        std::to_string(file.size()) + " lines).";
            return;
        }
        file.insert(file.begin() + static_cast<std::ptrdiff_t>(insert_at), h.new_lines.begin(), h.new_lines.end());
        return;
    }

    const size_t start_idx = static_cast<size_t>(h.old_start - 1);
    if (!lines_match(file, start_idx, h.old_lines, error_out)) {
        return;
    }
    file.erase(file.begin() + static_cast<std::ptrdiff_t>(start_idx),
               file.begin() + static_cast<std::ptrdiff_t>(start_idx + h.old_lines.size()));
    file.insert(file.begin() + static_cast<std::ptrdiff_t>(start_idx), h.new_lines.begin(), h.new_lines.end());
}

} // namespace

std::optional<std::string> apply_unified_diff(std::string_view file_text, std::string_view diff_text,
                                              std::string &error_out) {
    std::vector<std::string> file_lines = split_lines(file_text);
    // If file_text is non-empty but doesn't end with \n, split_lines still gives last segment — OK.

    std::vector<std::string> diff_lines = split_lines(diff_text);
    size_t i = 0;
    while (i < diff_lines.size() && diff_lines[i].empty()) {
        ++i;
    }

    bool saw_dev_null = false;
    // Skip diff --git and metadata until --- or @@
    while (i < diff_lines.size()) {
        if (starts_with(diff_lines[i], "diff --git")) {
            ++i;
            continue;
        }
        if (starts_with(diff_lines[i], "index ")) {
            ++i;
            continue;
        }
        if (starts_with(diff_lines[i], "new file mode") || starts_with(diff_lines[i], "deleted file mode") ||
            starts_with(diff_lines[i], "similarity index") || starts_with(diff_lines[i], "rename from") ||
            starts_with(diff_lines[i], "rename to")) {
            ++i;
            continue;
        }
        if (starts_with(diff_lines[i], "Binary files ") || starts_with(diff_lines[i], "GIT binary patch")) {
            error_out = "Binary patches are not supported.";
            return std::nullopt;
        }
        break;
    }

    if (i < diff_lines.size() && starts_with(diff_lines[i], "--- ")) {
        std::string rest(diff_lines[i].substr(4));
        trim_in_place(rest);
        if (rest == "/dev/null" || starts_with(rest, "/dev/null")) {
            saw_dev_null = true;
        }
        ++i;
    }

    if (i < diff_lines.size() && starts_with(diff_lines[i], "+++ ")) {
        ++i;
    }

    std::vector<ParsedHunk> hunks;
    while (i < diff_lines.size()) {
        while (i < diff_lines.size() && diff_lines[i].empty()) {
            ++i;
        }
        if (i >= diff_lines.size()) {
            break;
        }
        if (starts_with(diff_lines[i], "--- ") || starts_with(diff_lines[i], "diff --git")) {
            error_out = "Multiple files in one diff are not supported; use a single-file unified diff.";
            return std::nullopt;
        }
        if (!starts_with(diff_lines[i], "@@")) {
            error_out = "Expected hunk header (@@) or end of diff, got: " + diff_lines[i].substr(0, 60);
            return std::nullopt;
        }
        ParsedHunk h;
        if (!parse_hunk_header(diff_lines[i], h, error_out)) {
            return std::nullopt;
        }
        ++i;
        if (!parse_hunk_body(diff_lines, i, h, error_out)) {
            return std::nullopt;
        }
        hunks.push_back(std::move(h));
    }

    if (hunks.empty()) {
        error_out = "No hunks found in unified diff.";
        return std::nullopt;
    }

    if (file_lines.empty() && !saw_dev_null && file_text.empty()) {
        // empty file without /dev/null might still be valid if first hunk is -0,0
        const bool inserts_only = std::all_of(hunks.begin(), hunks.end(), [](const ParsedHunk &hu) {
            return hu.old_count == 0;
        });
        if (!inserts_only) {
            error_out = "File is empty but diff expects existing content; use --- /dev/null for new files.";
            return std::nullopt;
        }
    }

    if (!file_lines.empty() || !file_text.empty()) {
        if (saw_dev_null && !file_text.empty()) {
            error_out = "Diff indicates new file (/dev/null) but content was provided.";
            return std::nullopt;
        }
    }

    std::vector<size_t> order(hunks.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (hunks[a].old_start != hunks[b].old_start) {
            return hunks[a].old_start > hunks[b].old_start;
        }
        return a > b;
    });

    for (size_t o : order) {
        apply_one_hunk(file_lines, hunks[o], error_out);
        if (!error_out.empty()) {
            return std::nullopt;
        }
    }

    bool eof_newline = true;
    for (const std::string &dl : diff_lines) {
        if (starts_with(dl, "\\")) {
            std::string tail = dl.size() > 1 ? dl.substr(1) : "";
            trim_in_place(tail);
            if (tail == "No newline at end of file") {
                eof_newline = false;
            }
        }
    }

    std::ostringstream out;
    for (size_t j = 0; j < file_lines.size(); ++j) {
        out << file_lines[j];
        if (j + 1 < file_lines.size()) {
            out << '\n';
        } else if (eof_newline) {
            out << '\n';
        }
    }
    return out.str();
}

} // namespace synthorcha
