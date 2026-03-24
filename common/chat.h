#ifndef __SYNTHORCHA_CHAT_H__
#define __SYNTHORCHA_CHAT_H__

#include <string>
#include <vector>

namespace synthorcha {

    struct ChatParameters {
        bool addGenPrompt = true; // Whether to add a generation prompt at the end of the formatted chat messages.
        bool enableThinking = true; // Whether to include reasoning in the formatted chat messages for assistant role.
    };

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
        Assistant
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
    };

    /**
     * Utility functions for converting between ChatRole and string representations, as well as formatting chat messages.
     */
    std::string chat_role_to_string(ChatRole role);
    ChatRole chat_string_to_role(const std::string& role_str);

    /**
     * Functions for formatting chat messages into a string representation suitable for input to a language model.
     * - chat_message_format_batch: Formats a vector of ChatMessage objects into a single string, with each message separated by a newline.
     * - chat_message_format_single: Formats a vector of ChatMessage objects into a single string, concatenating all messages together without newlines.
     */
    std::string chat_message_format_batch(const ChatParameters &parameters, std::vector<ChatMessage>& messages);
    std::string chat_message_format_single(const ChatParameters &parameters, std::vector<ChatMessage>& messages, const ChatMessage& newMessage);

    /**
    * Parses a raw response from the language model into a ChatMessage object, extracting the role, content, and reasoning.
    * - response: The raw response string from the language model.
    * - is_partial: Whether the response is a partial response (e.g., during streaming generation).
    * - parameters: ChatParameters that may affect how the response is parsed.
    * Returns a ChatMessage object representing the parsed response.
    */
    ChatMessage chat_message_parse(const std::string& response, bool is_partial, const ChatParameters& parameters);
}


#endif /* __SYNTHORCHA_CHAT_H__ */