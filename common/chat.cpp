#include <stdexcept>
#include <sstream>

#include "chat.h"

std::string synthorcha::chat_role_to_string(const ChatRole role) {
    if (role == ChatRole::System) return "system";
    if (role == ChatRole::User) return "user";
    if (role == ChatRole::Assistant) return "assistant";
    return "unknown";
}

synthorcha::ChatRole synthorcha::chat_string_to_role(const std::string &role_str) {
    if (role_str == "system") return ChatRole::System;
    if (role_str == "user") return ChatRole::User;
    if (role_str == "assistant") return ChatRole::Assistant;
    throw std::invalid_argument("Invalid role string: " + role_str);
}

std::string synthorcha::
chat_message_format_batch(const ChatParameters &parameters, std::vector<ChatMessage> &messages) {
    std::ostringstream formatted;
    size_t index = 0;
    for (const auto &[role, content, reasoning] : messages) {
        if (role == ChatRole::System && index > 0) {
            throw std::invalid_argument("System messages must be the first message in the conversation.");
        }

        formatted << "<|im_start|>" << chat_role_to_string(role) << "\n";
        if (role == ChatRole::Assistant && !reasoning.empty()) {
            formatted << "<think>\n" << reasoning << "\n</think>\n\n";
        }
        formatted << content << "<|im_end|>\n";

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

std::string synthorcha::chat_message_format_single(const ChatParameters &parameters, std::vector<ChatMessage> &messages,
    const ChatMessage &newMessage) {
    const std::string oldContent = chat_message_format_batch(parameters, messages);

    messages.push_back(newMessage);

    // Remove the old content from the new content to get only the new message formatted
    if (std::string newContent = chat_message_format_batch(parameters, messages); newContent.find(oldContent) == 0) {
        return newContent.substr(oldContent.size());
    }

    throw std::runtime_error("Failed to format single chat message: new content does not contain old content.");
}

synthorcha::ChatMessage synthorcha::chat_message_parse(const std::string &response, bool is_partial,
    const ChatParameters &parameters) {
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

        if (response.find_first_of("\n\n") == 0) {
            contentStartPos += 2; // skip leading newlines after </think>
        }

        message.content = response.substr(contentStartPos);
    } catch (const std::exception &e) {
        fprintf(stderr, "failed to parse chat message: %s\n", e.what());
    }

    return message;
}
