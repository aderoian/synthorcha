#ifndef __SYNTHORCHA_CHAT_H__
#define __SYNTHORCHA_CHAT_H__

#include <string>
#include <vector>

#include "nlohmann/json.hpp"
using json = nlohmann::ordered_json;

namespace synthorcha {
    /**
     * ChatRole defines the role of a message in a chat conversation.
     * - System: Messages from the system, such as instructions or context.
     * - User: Messages from the user, representing their input or queries.
     * - Assistant: Messages from the assistant, representing its responses or actions.
     * - Role: A generic role that can be used for any message that doesn't fit the other categories.
     */
    enum class ChatRole {
        System,
        User,
        Assistant,
        Tool
    };

    /**
     * ChatTool represents a tool that can be used in a chat conversation, consisting of a name, description, and parameters.
     * - name: The name of the tool, which can be referenced in chat messages.
     * - description: A brief description of what the tool does and how it can be used.
     * - parameters: A string representation of the parameters required to use the tool, which can be parsed by the tool when called.
     */
    struct ChatTool {
        std::string name;
        std::string description;
        std::string parameters;
    };

    /**
     * ChatToolCall represents a call to a tool within a chat message, consisting of the tool's name and its arguments.
     * - name: The name of the tool being called.
     * - arguments: The arguments passed to the tool, typically in a string format that can be parsed by the tool.
     */
    struct ChatToolCall {
        std::string name;
        std::string arguments;
    };

    /**
     * ChatMessage represents a single message in a chat conversation, consisting of a role, content, and optional reasoning.
     * - role: The role of the message (System, User, Assistant, Role).
     * - content: The actual text content of the message.
     * - reasoning: Optional field that can contain additional reasoning or context for the message.
     */
    struct ChatMessage {
        ChatRole role;
        std::string content;
        std::string reasoning;
        std::vector<ChatToolCall> toolCalls;
    };

    /**
     * ChatParameters defines parameters for formatting chat messages, including whether to add a generation prompt and whether to include reasoning for assistant messages.
     * - addGenPrompt: If true, a generation prompt will be added at the end of the formatted chat messages.
     * - enableThinking: If true, reasoning will be included in the formatted chat messages for assistant role.
     * - tools: A list of tools that may be used in the chat, which can be referenced in the messages.
     */
    struct ChatParameters {
        bool addGenPrompt = true; // Whether to add a generation prompt at the end of the formatted chat messages.
        bool enableThinking = true; // Whether to include reasoning in the formatted chat messages for assistant role.
        std::vector<ChatTool> tools; // List of tools that may be used in the chat
    };

    /**
     * Utility functions for converting between ChatRole and string representations, as well as formatting chat messages.
     */
    std::string chat_role_to_string(ChatRole role);

    ChatRole chat_string_to_role(const std::string &role_str);

    /**
     * Functions for formatting chat messages into a string representation suitable for input to a language model.
     * - chat_message_format_batch: Formats a vector of ChatMessage objects into a single string, with each message separated by a newline.
     * - chat_message_format_single: Formats a vector of ChatMessage objects into a single string, concatenating all messages together without newlines.
     */
    std::string chat_message_format_batch(const ChatParameters &parameters, const std::vector<ChatMessage> &messages);

    std::string chat_message_format_single(const ChatParameters &parameters, std::vector<ChatMessage> &messages,
                                           const ChatMessage &newMessage);

    /**
     * Parses a JSON array of tools into a vector of ChatTool objects, compatible with OpenAI's tool format.
     * - tools: A JSON array where each element represents a tool with its name, description, and parameters.
     * Returns a vector of ChatTool objects parsed from the input JSON.
     */
    std::vector<ChatTool> chat_parse_tools_oaicompat(const nlohmann::ordered_json &tools);

    /**
     * Parses a raw response from the language model into a ChatMessage object, extracting the role, content, and reasoning.
     * - response: The raw response string from the language model.
     * Returns a ChatMessage object representing the parsed response.
     */
    ChatMessage chat_message_parse(const std::string &response);
}


#endif /* __SYNTHORCHA_CHAT_H__ */
