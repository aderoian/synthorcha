#ifndef __SYNTHORCHA_PATCH_TOOL_H__
#define __SYNTHORCHA_PATCH_TOOL_H__

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <unistd.h>

#include "sandbox.h"
#include "tool.h"
#include "unified_diff.h"

namespace synthorcha {

namespace {

void replace_crlf_with_lf(std::string &s) {
    size_t p = 0;
    while ((p = s.find("\r\n", p)) != std::string::npos) {
        s.replace(p, 2, "\n");
        p += 1;
    }
    p = 0;
    while ((p = s.find('\r', p)) != std::string::npos) {
        s[p] = '\n';
        ++p;
    }
}

std::string read_file_text(const Path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    std::ostringstream oss;
    oss << in.rdbuf();
    return oss.str();
}

bool plus_line_basename_matches(const std::string &diff_text, const Path &target_path) {
    std::istringstream iss(diff_text);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.size() >= 4 && line.compare(0, 4, "+++ ") == 0) {
            std::string rest = line.substr(4);
            while (!rest.empty() && (rest.back() == '\r' || rest.back() == '\n')) {
                rest.pop_back();
            }
            const auto slash = rest.find_last_of('/');
            const std::string_view base = slash == std::string::npos ? std::string_view(rest)
                                                                     : std::string_view(rest).substr(slash + 1);
            if (base.empty() || base == "/dev/null") {
                return true;
            }
            return target_path.filename().string() == std::string(base);
        }
    }
    return true;
}

} // namespace

class ApplyUnifiedDiffTool : public Tool {
public:
    std::string name() const override { return "apply_unified_diff"; }
    std::string description() const override {
        return "Apply a single-file unified diff to an existing file under the sandbox (or create a new file when "
               "the diff uses --- /dev/null). Provide the absolute target path and the diff text; paths in ---/+++ "
               "lines are hints only—the JSON path is the file that is written. Use standard unified diff format "
               "(context lines with a leading space, removals with '-', additions with '+'). Prefer small hunks with "
               "a few lines of context. Line endings in the working copy are normalized to LF before patching.";
    }

    json schema() const override {
        return {{"type", "object"},
                {"properties",
                 {{"path", {{"type", "string"}, {"description", "Absolute path to the file to create or modify."}}},
                  {"diff",
                   {{"type", "string"},
                    {"description", "Unified diff body (---, +++, @@ hunks). Single file only."}}},
                  {"patch",
                   {{"type", "string"},
                    {"description", "Alias for 'diff' if you prefer that name."}}}}},
                {"required", {"path"}}};
    }

    std::string execute(const json & /*args*/) override {
        throw std::runtime_error("Tool cannot be used outside a sandbox.");
    }

    std::string execute_sandboxed(const std::shared_ptr<Sandbox> &sandbox, const json &args) override {
        if (!args.contains("path")) {
            return "Error: malformed tool parameters (missing path).";
        }
        if (!args.contains("diff") && !args.contains("patch")) {
            return "Error: malformed tool parameters (missing 'diff' or 'patch').";
        }

        Path path = args.at("path").get<std::string>();
        if (path.is_relative()) {
            return "Sandbox Error: relative paths are not allowed. Please provide an absolute path within the "
                   "sandbox working directory.";
        }
        if (!sandbox->test_directory_access(path)) {
            return "Sandbox Error: access prohibited to path: '" + path.string() + "'.";
        }
        if (sandbox->get_working_directory().read_only) {
            return "Sandbox Error: write operations are not allowed in read-only sandbox.";
        }

        std::string diff_text = args.contains("diff") ? args.at("diff").get<std::string>() : args.at("patch").get<std::string>();
        if (!plus_line_basename_matches(diff_text, path)) {
            return "Error: the +++ line in the diff does not match the basename of the target path.";
        }

        std::string file_text = read_file_text(path);
        replace_crlf_with_lf(file_text);
        replace_crlf_with_lf(diff_text);

        std::string err;
        std::optional<std::string> result = apply_unified_diff(file_text, diff_text, err);
        if (!result) {
            return "Error: " + err;
        }

        const Path parent = path.parent_path();
        if (!parent.empty()) {
            std::filesystem::create_directories(parent);
        }

        Path tmp = path;
        tmp += ".synthorcha_patch.";
        tmp += std::to_string(static_cast<long long>(getpid()));
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            if (!out) {
                return "Error: could not open temporary file for writing.";
            }
            out << *result;
            if (!out.good()) {
                std::filesystem::remove(tmp);
                return "Error: failed to write patched content.";
            }
        }
        std::error_code ec;
        std::filesystem::rename(tmp, path, ec);
        if (ec) {
            std::filesystem::remove(tmp);
            return "Error: could not replace target file: " + ec.message();
        }
        return "Patch applied successfully.";
    }

    bool isSandboxed() const override { return true; }
};

} // namespace synthorcha

#endif /* __SYNTHORCHA_PATCH_TOOL_H__ */
