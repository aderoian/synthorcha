#ifndef __SYNTHORCHA_AGENT_H__
#define __SYNTHORCHA_AGENT_H__

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "llama.h"
#include "chat.h"

#include "tool.h"

struct llama_context;

namespace synthorcha {
    class Agent {
        // Model and inference state
        std::string model_path;
        llama_context *context;
        llama_sampler *sampler;
        llama_model *model;

        ChatMessage system_message;
        std::vector<std::shared_ptr<Tool> > registered_tools;
        std::vector<ChatMessage> conversation_history;
        ChatParameters parser_params;

    public:
        class AgentGenerationException : public std::runtime_error {
        public:
            explicit AgentGenerationException(const std::string &message) : std::runtime_error(message) {
            }
        };

        Agent(const std::string &model_path, int n_gpu_layers, uint32_t n_ctx);

        ~Agent();

        /**
         * Add a sampler to the agent's chain of samplers.
         * @note The agent takes ownership of the sampler and will free it when the agent is destroyed.
         *
         * @param chained_sampler The sampler to add to the agent's chain of samplers.
         */
        void agent_sampler_chain_add(llama_sampler *chained_sampler) const;

        void register_tool(const std::shared_ptr<Tool> &tool) {
            this->registered_tools.push_back(tool);
        }

        void register_tools(const std::vector<std::shared_ptr<Tool> > &tools) {
            for (const auto &tool: tools) {
                register_tool(tool);
            }
        }

        void set_system_message(const std::string &sys_msg) {
            this->system_message = ChatMessage{ChatRole::System, sys_msg, ""};
        }

        /**
         * Sends a user message and generates a response from the agent.
         *
         * @param prompt The input prompt to generate a response for.
         * @return The generated response as a string. Returns std::nullopt if there was an error during generation.
         */
        std::optional<ChatMessage> prompt(const std::string &prompt);

        const ChatMessage &get_system_message() const {
            return system_message;
        }

        const std::vector<ChatMessage> &get_conversation_history() const {
            return conversation_history;
        }

        const std::vector<std::shared_ptr<Tool> > &get_registered_tools() const {
            return registered_tools;
        }

        const ChatParameters &get_parser_params() const {
            return parser_params;
        }

    private:
        std::optional<ChatMessage> prompt_system(const std::string &prompt);

        std::string generate(const std::string &prompt) const;

        std::optional<ChatMessage> message_impl(const std::string &formattedPrompt);

        std::optional<ChatMessage> message_tool(const ChatToolCall &call);
    };
}

#endif /* __SYNTHORCHA_AGENT_H__ */
