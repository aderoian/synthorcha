#include "llama.h"
#include "model.h"

namespace synthorcha {

    llama_model *ModelManager::load_model(const char *model_path, const int n_gl) {
        ModelManager *manager = get_model_manager();

        unload_model(); // Unload any existing model

        llama_model_params model_params = llama_model_default_params();
        model_params.n_gpu_layers = n_gl;

        manager->model = llama_model_load_from_file(model_path, model_params);
        return manager->model;
    }

    void ModelManager::unload_model() {
        if (ModelManager *manager = get_model_manager(); manager->model) {
            llama_model_free(manager->model);
            manager->model = nullptr;
        }
    }
}