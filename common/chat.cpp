#include <stdexcept>
#include <sstream>

#include "nlohmann/json.hpp"

#include "chat.h"

using json = nlohmann::ordered_json;

namespace synthorcha {
    static inline void trim(std::string &s) {
        size_t start = s.find_first_not_of(" \n\r\t");
        size_t end = s.find_last_not_of(" \n\r\t");

        if (start == std::string::npos) {
            s.clear();
            return;
        }

        s = s.substr(start, end - start + 1);
    }

    std::string chat_role_to_string(const ChatRole role) {
        if (role == ChatRole::System) return "system";
        if (role == ChatRole::User) return "user";
        if (role == ChatRole::Assistant) return "assistant";
        if (role == ChatRole::Tool) return "tool";
        return "unknown";
    }

    ChatRole chat_string_to_role(const std::string &role_str) {
        if (role_str == "system") return ChatRole::System;
        if (role_str == "user") return ChatRole::User;
        if (role_str == "assistant") return ChatRole::Assistant;
        if (role_str == "tool") return ChatRole::Tool;
        throw std::invalid_argument("Invalid role string: " + role_str);
    }

    std::string
    chat_message_format_batch(const ChatParameters &parameters, const std::vector<ChatMessage> &messages) {
        std::ostringstream formatted;
        size_t index = 0;
        for (const auto &[role, content, reasoning, tools]: messages) {
            formatted << "<|im_start|>" << chat_role_to_string(role) << "\n";

            if (role == ChatRole::System) {
                if (index != 0) {
                    throw std::invalid_argument("System messages must be the first message in the conversation.");
                }

                if (!parameters.tools.empty()) {
                    formatted << "# Tools\n\nYou have access to the following functions:\n\n<tools>";

                    for (const auto &tool: parameters.tools) {
                        formatted << "\n -" << json{
                            {"name", tool.name},
                            {"description", tool.description},
                            {"parameters", json::parse(tool.parameters)}
                        }.dump();
                    }

                    formatted << "\n</tools>\n\n"
                            << "If you choose to call a function ONLY reply in the following format with NO suffix:\n\n"
                            <<
                            "<tool_call>\n<function=example_function_name>\n<parameter=example_parameter_1>\nvalue_1\n</parameter>\n<parameter=example_parameter_2>\nThis is the value for the second parameter\nthat can span\nmultiple lines\n</parameter>\n</function>\n</tool_call>\n\n"
                            <<
                            "<IMPORTANT>\nReminder:\n- Function calls MUST follow the specified format: an inner <function=...></function> block must be nested within <tool_call></tool_call> XML tags\n- Required parameters MUST be specified\n"
                            <<
                            "- You may provide optional reasoning for your function call in natural language BEFORE the function call, but NOT after\n- If there is no function call available, answer the question like normal with your current knowledge and do not tell the user about function calls\n</IMPORTANT>\n\n";
                }
                formatted << content << "<|im_end|>\n";
            }

            if (role == ChatRole::Assistant && !reasoning.empty()) {
                formatted << "<think>\n" << reasoning << "\n</think>\n\n"
                        << content << "<|im_end|>\n";
            }

            if (role == ChatRole::Tool) {
                formatted << "<tool_response>" << content << "</tool_response>\n<|im_end|>\n";
            }

            if (role != ChatRole::System && role != ChatRole::Tool) {
                formatted << content << "<|im_end|>\n";
            }

            if (parameters.addGenPrompt && index == messages.size() - 1 && messages.back().role == ChatRole::User) {
                if (parameters.enableThinking) {
                    formatted << "<|im_start|>assistant\n<think>\n";
                } else {
                    formatted << "<|im_start|>assistant\n<think>\n\n<think>\n";
                }
            }

            index++;
        }
        return formatted.str();
    }

    std::string chat_message_format_single(const ChatParameters &parameters, std::vector<ChatMessage> &messages,
                                           const ChatMessage &newMessage) {
        const std::string oldContent = chat_message_format_batch(parameters, messages);

        messages.push_back(newMessage);

        // Remove the old content from the new content to get only the new message formatted
        if (std::string newContent = chat_message_format_batch(parameters, messages);
            newContent.find(oldContent) == 0) {
            return newContent.substr(oldContent.size());
        }

        throw std::runtime_error("Failed to format single chat message: new content does not contain old content.");
    }

    std::vector<ChatTool> chat_parse_tools_oaicompat(const nlohmann::ordered_json &tools) {
        std::vector<ChatTool> result;

        try {
            if (!tools.is_null()) {
                if (!tools.is_array()) {
                    throw std::invalid_argument("Expected 'tools' to be an array, got " + tools.dump());
                }

                for (const auto &tool: tools) {
                    if (!tool.contains("type")) {
                        throw std::invalid_argument("Missing tool type: " + tool.dump());
                    }
                    if (const auto &type = tool.at("type"); !type.is_string() || type != "function") {
                        throw std::invalid_argument("Unsupported tool type: " + tool.dump());
                    }
                    if (!tool.contains("function")) {
                        throw std::invalid_argument("Missing tool function: " + tool.dump());
                    }

                    const auto &function = tool.at("function");
                    result.push_back({
                        .name = function.at("name"),
                        .description = function.value("description", ""),
                        .parameters = function.value("parameters", json::object()).dump(),
                    });
                }
            }
        } catch (const std::exception &e) {
            throw std::runtime_error("Failed to parse tools: " + std::string(e.what()) + "; tools = " + tools.dump(2));
        }

        return result;
    }

    ChatMessage chat_message_parse(const std::string &response) {
        ChatMessage message;
        message.role = ChatRole::Assistant;

        try {
            size_t thinkEndPos = response.find("</think>");
            size_t contentStartPos = 0;
            if (thinkEndPos != std::string::npos) {
                size_t thinkStart = 0; // TODO: Is this always going to be at position zero?
                contentStartPos = thinkEndPos + std::string("</think>").size();
                message.reasoning = response.substr(thinkStart, thinkEndPos - thinkStart);
            }

            trim(message.reasoning);

            size_t toolStartPos = response.find("<tool_call>");
            if (toolStartPos != std::string::npos) {
                ChatToolCall toolCall;
                std::map<std::string, std::string> parameters;

                size_t toolEndPos = response.find("</tool_call>", toolStartPos);
                if (toolEndPos == std::string::npos) {
                    throw std::invalid_argument("Missing </tool_call>");
                }

                // Extract inner content
                size_t contentStart = toolStartPos + std::string("<tool_call>").length();
                std::string content = response.substr(contentStart, toolEndPos - contentStart);

                trim(content);

                // ---- Parse function name ----
                size_t funcStart = content.find("<function=");
                if (funcStart == std::string::npos) {
                    throw std::invalid_argument("Missing <function=...>");
                }

                size_t funcNameStart = funcStart + std::string("<function=").length();
                size_t funcEnd = content.find('>', funcNameStart);

                if (funcEnd == std::string::npos) {
                    throw std::invalid_argument("Malformed <function=...>");
                }

                toolCall.name = content.substr(funcNameStart, funcEnd - funcNameStart);
                trim(toolCall.name);

                // ---- Parse parameters ----
                size_t searchPos = funcEnd;

                while (true) {
                    size_t paramStart = content.find("<parameter=", searchPos);
                    if (paramStart == std::string::npos) break;

                    size_t paramNameStart = paramStart + std::string("<parameter=").length();
                    size_t paramNameEnd = content.find('>', paramNameStart);

                    if (paramNameEnd == std::string::npos) {
                        throw std::invalid_argument("Malformed <parameter=...>");
                    }

                    std::string paramName = content.substr(paramNameStart, paramNameEnd - paramNameStart);
                    trim(paramName);

                    // Find closing tag
                    size_t valueStart = paramNameEnd + 1;
                    size_t paramClose = content.find("</parameter>", valueStart);

                    if (paramClose == std::string::npos) {
                        throw std::invalid_argument("Missing </parameter>");
                    }

                    std::string value = content.substr(valueStart, paramClose - valueStart);
                    trim(value);

                    parameters[paramName] = value;

                    // Move forward
                    searchPos = paramClose + std::string("</parameter>").length();
                }

                nlohmann::json args = nlohmann::json::object();

                for (const auto &[key, value]: parameters) {
                    if (value == "true") {
                        args[key] = true;
                    } else if (value == "false") {
                        args[key] = false;
                    } else {
                        try {
                            size_t pos;
                            int i = std::stoi(value, &pos);
                            if (pos == value.size()) {
                                args[key] = i;
                                continue;
                            }
                        } catch (...) {
                        }

                        try {
                            size_t pos;
                            double d = std::stod(value, &pos);
                            if (pos == value.size()) {
                                args[key] = d;
                                continue;
                            }
                        } catch (...) {
                        }

                        args[key] = value; // fallback string
                    }
                }

                toolCall.arguments = args.dump();
                message.toolCalls.push_back(toolCall);
            }

            message.content = response.substr(contentStartPos);
            trim(message.content);
        } catch (const std::exception &e) {
            fprintf(stderr, "failed to parse chat message: %s\n", e.what());
        }

        return message;
    }
}
