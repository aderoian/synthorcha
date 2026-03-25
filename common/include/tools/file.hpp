#ifndef __SYNTHORCHA_FILE_TOOL_H__
#define __SYNTHORCHA_FILE_TOOL_H__

#include <fstream>

#include "sandbox.h"
#include "tool.h"

namespace synthorcha {
    class BasicFileOperation : public Tool {
    public:
        std::string name() const override { return "file_operation"; }
        std::string description() const override { return "Execute a file I/O operation."; }

        json schema() const override {
            return {
                {"type", "object"},
                {"properties", {
                    {"file_op", {{"type", "string"}, {"description", "File operation: read, write, delete, list"}}},
                    {"path", {{"type", "string"}, {"description", "Path to the file"}}},
                    {"content", {{"type", "string"}, {"description", "Content to write (for write operation)"}}},
                    {"start", {{"type", "string"}, {"description", "Start position for read operation (optional, default: 0)"}}},
                    {"length", {{"type", "string"}, {"description", "Number of bytes to read (optional, default: read until end of file)"}}}}},
                    {"required", {{"file_op", "path"}}}
            };
        }

        std::string execute(const json &args) override {
            throw std::runtime_error("Tool cannot be used outside a sandbox.");
        }

        std::string execute_sandboxed(const std::shared_ptr<Sandbox> &sandbox, const json& args) override {
            if (!args.contains("file_op") || !args.contains("path")) {
                return "Error: malformed tool parameters.";
            }

            std::string file_op = args.at("file_op");
            Path path = args.at("path");
            if (path.is_relative()) {
                return "Sandbox Error: relative paths are not allowed. Please provide an absolute path within the sandbox working directory.";
            }

            if (!sandbox->test_directory_access(path)) {
                return "Sandbox Error: access prohibited to path: '" + path.string() + "'.";
            }

            if (file_op == "read") {
                std::ifstream file(path);
                if (!file.is_open()) {
                    return "Error: could not open file for reading.";
                }

                std::streamsize start = 0;
                std::streamsize length = 0;
                if (args.contains("start")) {
                    start = args.at("start").get<std::streamsize>();
                }
                if (args.contains("length")) {
                    length = args.at("length").get<std::streamsize>();
                }

                file.seekg(0, std::ios::end);
                if (unsigned long file_size = file.tellg(); start > file_size) {
                    file.close();
                    return "Error: start position is beyond end of file.";
                }

                file.seekg(start, std::ios::beg);
                std::string content;
                try {
                    if (length > 0) {
                        file.read(&content[0], length);
                    } else {
                        content.assign((std::istreambuf_iterator(file)), std::istreambuf_iterator<char>());
                    }
                } catch (const std::exception &e) {
                    file.close();
                    return "Error: failed to read file content: " + std::string(e.what());
                }
                file.close();
                return "File content: \n" + content;
            }

            if (file_op == "write") {
                if (sandbox->get_working_directory().read_only) {
                    return "Sandbox Error: write operations are not allowed in read-only sandbox.";
                }

                if (!args.contains("content")) {
                    return "Error: 'content' parameter is required for write operation.";
                }

                std::string content = args.at("content");
                std::ofstream file(path);
                if (!file.is_open()) {
                    std::filesystem::create_directories(path.parent_path());
                    file.open(path);
                    if (!file.is_open()) {
                        return "Error: could not open file for writing.";
                    }
                }
                file << content;
                file.close();
                return "File written successfully.";
            }

            if (file_op == "delete") {
                if (std::remove(path.c_str()) != 0) {
                    return "Error: could not delete file.";
                }
            }

            if (file_op == "list") {
                std::string result = "Directory contents:\n";
                try {
                    for (const auto& entry : std::filesystem::directory_iterator(path)) {
                        result += entry.path().filename().string() + (entry.is_directory() ? " [DIR]" : "") + "\n";
                    }
                } catch (const std::exception &e) {
                    return "Error: failed to list directory contents: " + std::string(e.what());
                }
                return result;
            }

            return "Unknown file operation: '" + file_op + "'. Supported operations are: read, write, delete, list.";
        }

        bool isSandboxed() const override { return true; }
    };
}

#endif /* __SYNTHORCHA_FILE_TOOL_H__ */