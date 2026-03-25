# synthorcha
Synthorcha is a **C++ AI LLM agent & agentic orchestration framework** built on [llama.cpp](https://github.com/ggml-org/llama.cpp). Its goals is to allow multiple AI agents to run 
concurrently, perform tasks, and collaborate using shared LLM models while efficiently managing GPU and CPU memory.

## Goals
- **Common Library**: Provide a common library for AI agent orchestration that can be used across different projects and applications.
    - Model loading and management
    - Agent lifecycle management
    - Tool calling, execution, and scheduling
    - Sandboxing and security
- **Performance**: Optimize for performance and resource efficiency, enabling multiple agents to run concurrently without significant degradation in performance.
- **Code Generation Orchestration**: Support code generation and execution, allowing agents to generate and execute code as part of their tasks.

## Features
- [x] Model Loading and Management
  - [x] Load models from disk
  - [ ] Support for multiple models
- [x] Agent API
  - [ ] Agent lifecycle management (creation, execution, termination)
  - [ ] Inter-agent communication and collaboration
- [ ] Tool Calling and Execution
  - [x] Define and register tools (API provided, implementation can be user-defined)
  - [ ] Schedule tool execution
  - [x] Handle tool results and errors
- [ ] Sandboxing and Security
  - [x] Simple sandboxing mechanism to restrict agent capabilities

## Usage
See the [client](./examples) a simple chatbot.

API documentation will be provided in the future.

## Contributing
Contributions are welcome! Please open an issue or submit a pull request.

## License
This project is licensed under the MIT License. See the [LICENSE](./LICENSE) file for details.

## Contact
Please feel free to reach out if you have any questions, suggestions, or want to contribute!
- Email: [armendero330@gmail.com](mailto:armendero330@gmail.com)
- GitHub: [aderoian](https://github.com/aderoian)
- Website: [https://www.armenderoian.dev](https://www.armenderoian.dev)