#include "chat.h"
#include "model.h"
#include "tool.h"
#include "agent.h"

#include "sandbox.h"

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
        this->parser_params = {
            .addGenPrompt = true,
            .enableThinking = true
        };
    }

    Agent::~Agent() {
        llama_sampler_free(this->sampler);
        llama_free(this->context);
    }

    void Agent::agent_sampler_chain_add(llama_sampler *chained_sampler) const {
        llama_sampler_chain_add(this->sampler, chained_sampler);
    }

    std::optional<ChatMessage> Agent::prompt_system(const std::string &prompt) {
        if (this->system_message.content.empty() || !this->conversation_history.empty()) {
            return std::nullopt;
            // System message can only be set once and must be the first message in the conversation
        }

        ChatMessage userMessage = {ChatRole::User, prompt, ""};

        // Parse tools once from OpenAI-compatible JSON and cache them
        if (!this->registered_tools.empty() && this->parser_params.tools.empty()) {
            const json toolsJson = tool_map_to_json(this->registered_tools);
            try {
                const json tools_def = json::parse(toolsJson.dump());
                this->parser_params.tools = chat_parse_tools_oaicompat(tools_def);
            } catch (const std::exception &e) {
                fprintf(stderr, "failed to parse tools JSON: %s\n", e.what());
            }
        }

        this->conversation_history.push_back(this->system_message);
        this->conversation_history.push_back(userMessage);

        return message_impl(chat_message_format_batch(this->parser_params, this->conversation_history));
    }

    std::optional<ChatMessage> Agent::prompt(const std::string &prompt) {
        if (this->conversation_history.empty()) {
            // If the system message hasn't been set yet, treat the first prompt as a system message
            return prompt_system(prompt);
        }

        const ChatMessage userMessage = {ChatRole::User, prompt, ""};
        const std::string formattedPrompt = chat_message_format_single(this->parser_params, this->conversation_history,
                                                                       userMessage);
        return message_impl(formattedPrompt);
    }

    std::string Agent::generate(const std::string &prompt) const {
        const llama_vocab *vocab = llama_model_get_vocab(this->model);
        std::string response;

        const bool is_first = llama_memory_seq_pos_max(llama_get_memory(context), 0) == -1;

        // tokenize the prompt
        const int n_prompt_tokens = -llama_tokenize(vocab, prompt.c_str(), prompt.size(), nullptr, 0, is_first, true);
        std::vector<llama_token> prompt_tokens(n_prompt_tokens);
        if (llama_tokenize(vocab, prompt.c_str(), prompt.size(), prompt_tokens.data(), prompt_tokens.size(), is_first,
                           true) < 0) {
            throw AgentGenerationException("Failed to tokenize the prompt");
        }

        // prepare a batch for the prompt
        llama_batch batch = llama_batch_get_one(prompt_tokens.data(), prompt_tokens.size());
        llama_token new_token_id;
        while (true) {
            // check if we have enough space in the context to evaluate this batch
            const int n_ctx = llama_n_ctx(context);
            if (const int n_ctx_used = llama_memory_seq_pos_max(llama_get_memory(context), 0) + 1;
                n_ctx_used + batch.n_tokens > n_ctx) {
                throw AgentGenerationException(
                    "Context window exceeded: used " + std::to_string(n_ctx_used) + " tokens, batch has " +
                    std::to_string(batch.n_tokens) + " tokens, but context window is only " + std::to_string(n_ctx) +
                    " tokens");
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

    std::string extract_between(const std::string &text, const std::string &start_tag, const std::string &end_tag) {
        size_t start = text.find(start_tag);
        if (start == std::string::npos) return "";
        start += start_tag.length();
        size_t end = text.find(end_tag, start);
        if (end == std::string::npos) return "";
        return text.substr(start, end - start);
    }

    std::optional<ChatMessage> Agent::message_impl(const std::string &formattedPrompt) {
        try {
            std::string response = generate(formattedPrompt);

            ChatMessage assistant_msg;
            assistant_msg.role = ChatRole::Assistant;

            try {
                // Let llama.cpp's chat parser interpret tool calls / reasoning from the raw response
                assistant_msg = chat_message_parse(response);
            } catch (const std::exception &e) {
                fprintf(stderr, "failed to parse assistant response, falling back to raw content: %s\n", e.what());
                assistant_msg.content = response;
            }

            this->conversation_history.push_back(assistant_msg);

            if (!assistant_msg.toolCalls.empty()) {
                std::optional<ChatMessage> toolResponse;
                for (const auto &toolCall: assistant_msg.toolCalls) {
                    toolResponse = message_tool(toolCall);
                }

                // TODO: Proper support for parallel tool calls instead of just taking the last one
                return *toolResponse;
            }

            return assistant_msg;
        } catch (const AgentGenerationException &e) {
            fprintf(stderr, "generation error: %s\n", e.what());
            return std::nullopt;
        }
    }

    std::optional<ChatMessage> Agent::message_tool(const ChatToolCall &call) {
        std::shared_ptr<Tool> tool;

        if (this->registered_tools.find(call.name) != this->registered_tools.end()) {
            tool = this->registered_tools.at(call.name);
        }

        // Execute the tool and capture its output as the content of the tool response message
        ChatMessage toolResponse = {
            .role = ChatRole::Tool,
            .content = call_tool(tool, call),
            .reasoning = ""
        };

        const std::string formattedPrompt = chat_message_format_single(this->parser_params, this->conversation_history,
                                                                       toolResponse);
        return message_impl(formattedPrompt);
    }

    std::string Agent::call_tool(const std::shared_ptr<Tool> &tool, const ChatToolCall &call) {
        return tool->execute(json::parse(call.arguments));
    }

    SandboxedAgent::SandboxedAgent(const std::string &model_path, const int n_gpu_layers, const uint32_t n_ctx,
                                   std::shared_ptr<Sandbox> sandbox) : Agent(model_path, n_gpu_layers, n_ctx) {
        this->sandbox = std::move(sandbox);
        this->sandbox->initialize();
    }

    void SandboxedAgent::set_system_message(const std::string &sys_msg) {
        this->system_message = ChatMessage{
            .role = ChatRole::System,
            .content = this->sandbox->get_system_message_prefix() + sys_msg + "\n\n",
            .reasoning = ""
        };
    }

    std::string SandboxedAgent::call_tool(const std::shared_ptr<Tool> &tool, const ChatToolCall &call) {
        return tool->execute_sandboxed(this->sandbox, json::parse(call.arguments));
    }
}
