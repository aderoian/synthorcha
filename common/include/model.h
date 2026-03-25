#ifndef __SYNTHORCHA_MODEL_H__
#define __SYNTHORCHA_MODEL_H__

struct llama_model;

namespace synthorcha {
    class ModelManager {
        llama_model *model;

    public:
        ModelManager() : model(nullptr) {}
        ~ModelManager() = default;

        /**
         * Load a model from the specified path with the given number of GPU layers.
         * If a model is already loaded, it will be unloaded before loading the new one.
         * @param model_path The file path to the model to be loaded.
         * @param n_gl The number of GPU layers to use for the model.
         * @return A pointer to the loaded llama_model, or nullptr if loading failed.
         */
        static llama_model *load_model(const char *model_path, int n_gl);

        /**
         * Unload the currently loaded model, if any. This will free the resources associated with the model.
         * After calling this function, the model pointer will be set to nullptr.
         */
        static void unload_model();

        llama_model *get_model() const { return model; }
    };

    /**
     * Get the singleton instance of the ModelManager. This function ensures that only one instance of ModelManager exists throughout the application.
     * @return A pointer to the singleton ModelManager instance.
     */
    inline ModelManager *get_model_manager() {
        static auto manager = ModelManager();
        return &manager;
    }

    /**
     * Unload the currently loaded model from the ModelManager singleton instance.
     * This is a convenience function that calls the unload_model method on the singleton instance.
     */
    inline void unload_model_manager() {
        ModelManager::unload_model();
    }
}

#endif /* __SYNTHORCHA_MODEL_H__ */