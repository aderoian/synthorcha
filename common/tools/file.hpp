#ifndef __SYNTHORCHA_FILE_TOOL_H__
#define __SYNTHORCHA_FILE_TOOL_H__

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
                            {"file_op", {{"type", "string"}, {"description", "File operation: read, write, delete"}}},
                            {"path", {{"type", "string"}, {"description", "Path to the file"}}},
                            {"content", {{"type", "string"}, {"description", "Content to write (for write operation)"}}}}},
                    {"required", {"city", "path"}}
            };
        }

        std::string execute(const json &args) override {
            std::string fileOp = args.value("file_op", "read");
            std::string path = args.value("path", "");
            std::string content = args.value("content", "");

            if (fileOp == "read") {
                // Dummy implementation: Replace with actual file reading logic
                return "File content from " + path;
            } else if (fileOp == "write") {
                // Dummy implementation: Replace with actual file writing logic
                return "Written to " + path + ": " + content;
            } else if (fileOp == "delete") {
                // Dummy implementation: Replace with actual file deletion logic
                return "Deleted file at " + path;
            } else {
                return "Unsupported file operation: " + fileOp;
            }
        }
    };
}

#endif /* __SYNTHORCHA_FILE_TOOL_H__ */