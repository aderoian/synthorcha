#ifndef __SYNTHORCHA_AGENT_H__
#define __SYNTHORCHA_AGENT_H__

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "llama.h"

struct llama_context;

namespace synthorcha {
    class Agent {
        std::string model_path;
        llama_context *context;
        llama_sampler *sampler;

        llama_model *model;
        std::vector<llama_chat_message> message_history;
        std::vector<char> formatted_history;
        uint32_t history_length = 0;

    public:

        class AgentGenerationException : public std::runtime_error {
        public:
            explicit AgentGenerationException(const std::string &message) : std::runtime_error(message) {}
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

        /**
         * Generate a response from the agent given a prompt.
         *
         * @param prompt The input prompt to generate a response for.
         * @return The generated response as a string.
         */
        std::optional<std::string> prompt(const std::string &prompt);
    private:
        std::string generate(const std::string &prompt) const;
    };
}

#endif /* __SYNTHORCHA_AGENT_H__ */