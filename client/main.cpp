#include <clocale>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <memory>
#include <optional>

#include "llama.h"
#include "agent.h"
#include "model.h"
#include "tool.h"
#include "tools/file.hpp"
#include "tools/patch.hpp"
#include "tools/weather.hpp"

static void print_usage(int, char ** argv) {
    printf("\nexample usage:\n");
    printf("\n    %s -m model.gguf [-c context_size] [-ngl n_gpu_layers] [--debug]\n", argv[0]);
    printf("\n");
}

static void configure_logger(const bool debug) {
    if (debug) {
        llama_log_set([](const ggml_log_level level, const char * text, void * /* user_data */) {
            if (level >= GGML_LOG_LEVEL_DEBUG) {
                fprintf(stderr, "%s\n", text);
            }
        }, nullptr);
    } else {
        llama_log_set([](const ggml_log_level level, const char * text, void * /* user_data */) {
            if (level >= GGML_LOG_LEVEL_ERROR) {
                fprintf(stderr, "%s\n", text);
            }
        }, nullptr);
    }
}

int main(const int argc, char ** argv) {
    std::setlocale(LC_NUMERIC, "C");

    std::string model_path;
    int ngl = 99;
    int n_ctx = 2048;
    bool debug = false;

    // parse command line arguments
    for (int i = 1; i < argc; i++) {
        try {
            if (strcmp(argv[i], "-m") == 0) {
                if (i + 1 < argc) {
                    model_path = argv[++i];
                } else {
                    print_usage(argc, argv);
                    return 1;
                }
            } else if (strcmp(argv[i], "-c") == 0) {
                if (i + 1 < argc) {
                    n_ctx = std::stoi(argv[++i]);
                } else {
                    print_usage(argc, argv);
                    return 1;
                }
            } else if (strcmp(argv[i], "-ngl") == 0) {
                if (i + 1 < argc) {
                    ngl = std::stoi(argv[++i]);
                } else {
                    print_usage(argc, argv);
                    return 1;
                }
            } else if (strcmp(argv[i], "--debug") == 0) {
                debug = true;
            } else {
                print_usage(argc, argv);
                return 1;
            }
        } catch (std::exception & e) {
            fprintf(stderr, "error: %s\n", e.what());
            print_usage(argc, argv);
            return 1;
        }
    }
    if (model_path.empty()) {
        print_usage(argc, argv);
        return 1;
    }

    // configure logging
    configure_logger(debug);

    // load dynamic backends
    ggml_backend_load_all();

    // load default tools
    synthorcha::ToolManager *tool_manager = synthorcha::getToolManager();
    tool_manager->registerTool(std::make_shared<synthorcha::WeatherTool>());
    tool_manager->registerTool(std::make_shared<synthorcha::BasicFileOperation>());
    tool_manager->registerTool(std::make_shared<synthorcha::ApplyUnifiedDiffTool>());

    // initialize sandbox
    std::shared_ptr<synthorcha::DirectoryBasedSandbox> sandbox = std::make_shared<synthorcha::DirectoryBasedSandbox>("./sandbox", false);
    sandbox->register_tool(tool_manager->getTool("file_operation"));
    sandbox->register_tool(tool_manager->getTool("apply_unified_diff"));

    // initialize the model
    synthorcha::SandboxedAgent chat(model_path, ngl, n_ctx, sandbox);
    chat.agent_sampler_chain_add(llama_sampler_init_min_p(0.05f, 1));
    chat.agent_sampler_chain_add(llama_sampler_init_temp(0.8f));
    chat.agent_sampler_chain_add(llama_sampler_init_dist(LLAMA_DEFAULT_SEED));

    chat.register_tools(synthorcha::getToolManager()->getTools());
    chat.set_system_message("You are a helpful assistant.");

    while (true) {
        // get user input
        printf("\033[32m> \033[0m");
        std::string user;
        std::getline(std::cin, user);

        if (user.empty()) {
            break;
        }

        std::optional<synthorcha::ChatMessage> response;
        response = chat.prompt(user);

        std::string fullHistory = synthorcha::chat_message_format_batch(chat.get_parser_params(), chat.get_conversation_history());

        printf("\033[33m--- Conversation History ---\033[0m\n");
        printf("%s\n", fullHistory.c_str());
        printf("\033[33m--- End of Conversation History ---\033[0m\n");
        printf("\033[34m%s\033[0m\n", response ? response->content.c_str() : "[no response]");
    }

    sandbox->cleanup();
    synthorcha::unload_model_manager();

    return 0;
}