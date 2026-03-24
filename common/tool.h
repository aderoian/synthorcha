#ifndef __SYNTHORCHA_TOOL_H__
#define __SYNTHORCHA_TOOL_H__

#include <string>
#include <map>
#include <memory>
#include <vector>

#include "nlohmann/json.hpp"
using json = nlohmann::ordered_json;

namespace synthorcha {
    class Tool;

    json tool_map_to_json(const std::map<std::string, std::shared_ptr<Tool>> &tools);
    json tool_list_to_json(const std::vector<std::shared_ptr<Tool>>& tools);

    json tool_parse_call(const std::string& model_output);

    /**
     * Abstract base class for tools that can be used by agents.
     * Tools are defined by their name, description, and a function that executes the tool given JSON arguments.
     * The schema function returns a JSON schema that describes the expected arguments for the tool.
     */
    class Tool {
    public:
        virtual ~Tool() = default;
        virtual std::string name() const = 0;
        virtual std::string description() const = 0;

        /**
         * Execute the tool with the given JSON arguments.
         * @param args The JSON arguments for the tool execution.
         * @return The result of the tool execution as a string.
         */
        virtual std::string execute(const json& args) = 0;

        /**
         * Return a JSON schema that describes the expected arguments for the tool.
         * @return A JSON object representing the schema for the tool's arguments.
         */
        virtual json schema() const = 0;
    };

    class ToolManager {
        std::map<std::string, std::shared_ptr<Tool>> tools_;
    public:
        ToolManager() = default;
        ~ToolManager() = default;

        void registerTool(const std::shared_ptr<Tool> &tool) {
            tools_[tool->name()] = tool;
        }

        std::shared_ptr<Tool> getTool(const std::string& name) const {
            if(const auto it = tools_.find(name); it != tools_.end()) return it->second;
            return nullptr;
        }

        std::vector<std::shared_ptr<Tool>> getTools() const {
            std::vector<std::shared_ptr<Tool>> tool_list;
            for (const auto& [name, tool] : tools_) {
                tool_list.push_back(tool);
            }
            return tool_list;
        }

        json getToolsJson() const {
            return tool_map_to_json(tools_);
        }
    };

    inline ToolManager* getToolManager() {
        static ToolManager instance;
        return &instance;
    }
}

#endif /* __SYNTHORCHA_TOOL_H__ */