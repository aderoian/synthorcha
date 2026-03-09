#include <cstring>

#include "model.h"
#include "agent.h"

namespace synthorcha {
    Agent::Agent(const std::string &model_path, const int n_gpu_layers, const uint32_t n_ctx) {
        this->model_path = model_path;

        this->model = ModelManager::load_model(model_path.c_str(), n_gpu_layers);
        if (!this->model) {
            throw std::runtime_error("Failed to load model from path: " + model_path);
        }
        
        llama_context_params ctx_params = llama_context_default_params();
        ctx_params.n_ctx = n_ctx;
        this->context = llama_init_from_model(this->model, ctx_params);
        if (!this->context) {
            throw std::runtime_error("Failed to create llama_context from model");
        }
        
        this->sampler = llama_sampler_chain_init(llama_sampler_chain_default_params());

        formatted_history = std::vector<char>(llama_n_ctx(this->context));
    }

    Agent::~Agent() {
        for (auto &[role, content] : message_history) {
            free(const_cast<char *>(content));
        }
        llama_sampler_free(this->sampler);
        llama_free(this->context);
    }

    void Agent::agent_sampler_chain_add(llama_sampler *chained_sampler) const {
        llama_sampler_chain_add(this->sampler, chained_sampler);
    }

    std::optional<std::string> Agent::prompt(const std::string &prompt) {
        const char * tmpl = llama_model_chat_template(model, nullptr);

        // add the user input to the message list and format it
        message_history.push_back({"user", strdup(prompt.c_str())});
        int new_len = llama_chat_apply_template(tmpl, message_history.data(), message_history.size(), true, formatted_history.data(), formatted_history.size());
        if (new_len > static_cast<int>(formatted_history.size())) {
            formatted_history.resize(new_len);
            new_len = llama_chat_apply_template(tmpl, message_history.data(), message_history.size(), true, formatted_history.data(), formatted_history.size());
        }
        if (new_len < 0) {
            fprintf(stderr, "failed to apply the chat template\n");
            return std::nullopt;
        }

        // remove previous messages to obtain the prompt to generate the response
        const std::string userMessage(formatted_history.begin() + history_length, formatted_history.begin() + new_len);

        // generate a response
        try {
            const std::string response = generate(userMessage);

            message_history.push_back({"assistant", strdup(response.c_str())});
            history_length = llama_chat_apply_template(tmpl, message_history.data(), message_history.size(), false, nullptr, 0);
            if (history_length < 0) {
                throw AgentGenerationException("Failed to apply the chat template to update the history length");
            }

            // add the response to the messages
            return message_history[message_history.size() - 1].content;
        } catch (const AgentGenerationException &e) {
            fprintf(stderr, "generation error: %s\n", e.what());
            return std::nullopt;
        }
    }

    std::string Agent::generate(const std::string &prompt) const {
        const llama_vocab *vocab = llama_model_get_vocab(this->model);
        std::string response;

        const bool is_first = llama_memory_seq_pos_max(llama_get_memory(context), 0) == -1;

        // tokenize the prompt
        const int n_prompt_tokens = -llama_tokenize(vocab, prompt.c_str(), prompt.size(), NULL, 0, is_first, true);
        std::vector<llama_token> prompt_tokens(n_prompt_tokens);
        if (llama_tokenize(vocab, prompt.c_str(), prompt.size(), prompt_tokens.data(), prompt_tokens.size(), is_first, true) < 0) {
            throw AgentGenerationException("Failed to tokenize the prompt");
        }

        // prepare a batch for the prompt
        llama_batch batch = llama_batch_get_one(prompt_tokens.data(), prompt_tokens.size());
        llama_token new_token_id;
        while (true) {
            // check if we have enough space in the context to evaluate this batch
            const int n_ctx = llama_n_ctx(context);
            if (const int n_ctx_used = llama_memory_seq_pos_max(llama_get_memory(context), 0) + 1; n_ctx_used + batch.n_tokens > n_ctx) {
                throw AgentGenerationException("Context window exceeded: used " + std::to_string(n_ctx_used) + " tokens, batch has " + std::to_string(batch.n_tokens) + " tokens, but context window is only " + std::to_string(n_ctx) + " tokens");
            }

            if (const int ret = llama_decode(context, batch); ret != 0) {
                throw AgentGenerationException("Failed to decode the batch: " + std::to_string(ret));
            }

            // sample the next token
            new_token_id = llama_sampler_sample(sampler, context, -1);

            // is it an end of generation?
            if (llama_vocab_is_eog(vocab, new_token_id)) {
                break;
            }

            // convert the token to a string, print it and add it to the response
            char buf[256];
            const int n = llama_token_to_piece(vocab, new_token_id, buf, sizeof(buf), 0, true);
            if (n < 0) {
                throw AgentGenerationException("Failed to convert token to piece: " + std::to_string(n));
            }

            std::string piece(buf, n);
            printf("%s", piece.c_str());
            fflush(stdout);
            response += piece;

            // prepare the next batch with the sampled token
            batch = llama_batch_get_one(&new_token_id, 1);
        }

        return response;
    }
}
