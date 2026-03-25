#include "sandbox.h"

#include <iostream>

namespace fs = std::filesystem;

namespace synthorcha {
    Sandbox::Sandbox(const std::string &path, const bool read_only) {
        this->working_directory = {
            .path = fs::absolute(fs::path(path)),
            .read_only = read_only
        };
    }

    std::optional<ChatMessage> Sandbox::execute_tool_call(const std::shared_ptr<Tool> tool,
                                                          const std::string &parameters) {
        if (!is_tool_allowed(tool)) {
            throw std::runtime_error("Tool '" + tool->name() + "' is not allowed in this sandbox.");
        }
    
        json args;
        try {
            args = json::parse(parameters);
        } catch (json::parse_error &e) {
            return ChatMessage{
                .role = ChatRole::Tool,
                .content = "Error: malformed tool parameters. Expected JSON format.",
                .reasoning = ""
            };
        }

        return ChatMessage{
            .role = ChatRole::Tool,
            .content = tool->execute_sandboxed(std::shared_ptr<Sandbox>(this), args),
            .reasoning = ""
        };
    }

    bool Sandbox::test_directory_access(const Path &filePath) const {
        // Check if the path is within the working directory
        Path full_path = fs::absolute(filePath);
        Path working_dir = fs::absolute(working_directory.path);
        return (full_path == working_dir || full_path.string().find(working_dir.string(), 0) == 0);
    }

    bool Sandbox::is_tool_allowed(const std::string &tool_name) const {
        for (const auto& tool : allowed_tools) {
            if (tool->name() == tool_name) {
                return true;
            }
        }
        return false;
    }

    void DirectoryBasedSandbox::initialize() {
        if (!fs::create_directories(this->working_directory.path) && !fs::exists(this->working_directory.path)) {
            throw std::runtime_error("Failed to create sandbox working directory: " + this->working_directory.path.string());
        }

        fs::permissions(this->working_directory.path, fs::perms::owner_all | fs::perms::group_all | fs::perms::others_all);
    }

    void DirectoryBasedSandbox::cleanup() {
        try {
            fs::remove_all(this->working_directory.path);
        } catch (const std::exception &e) {
            std::cerr << "Warning: failed to clean up sandbox working directory: " << e.what() << std::endl;
        }
    }

    std::string DirectoryBasedSandbox::get_system_message_prefix() const {
        std::ostringstream oss;
        oss << "You are working within a sandboxed environment with the following constraints:\n";
        oss << "- You have access to a working directory at '" << working_directory.path.string() << "'. You can read and write files within this directory, but you CANNOT access files outside of this directory.\n";
        if (working_directory.read_only) {
            oss << "- The sandbox is in read-only mode. You can read files within the working directory, but you CANNOT create, modify, or delete any files.\n";
        } else {
            oss << "- The sandbox is in read-write mode. You can read, create, modify, and delete files within the working directory.\n";
        }
        oss << "- The following tools are enabled in this sandbox:\n";
        for (const auto& tool : allowed_tools) {
            oss << "  - " << tool->name() << ": " << tool->description() << "\n";
        }
        return oss.str();
    }
}
