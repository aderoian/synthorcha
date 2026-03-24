#include "tool.h"

namespace synthorcha {
    json tool_map_to_json(const std::map<std::string, std::shared_ptr<Tool>> &tools) {
        json tool_defs = json::array();
        for (const auto &[name, tool] : tools) {
            tool_defs.push_back({
                {"type", "function"},
                {"function", {
                    {"name", tool->name()},
                    {"description", tool->description()},
                    {"parameters", tool->schema()}
                }}
            });
        }
        return tool_defs;
    }

    json tool_list_to_json(const std::vector<std::shared_ptr<Tool>> &tools) {
        json tool_defs = json::array();
        for (const auto &tool : tools) {
            tool_defs.push_back({
                {"type", "function"},
                {"function", {
                    {"name", tool->name()},
                    {"description", tool->description()},
                    {"parameters", tool->schema()}
                }}
            });
        }
        return tool_defs;
    }

    json tool_parse_call(const std::string& model_output) {
        try {
            return json::parse(model_output);
        } catch (...) {
            return json{}; // empty if parse fails
        }
    }
}
