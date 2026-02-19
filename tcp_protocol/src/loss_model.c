#include "../include/loss_model.h"
#include <stdlib.h>

void init_loss_model(loss_model_t *model, loss_model_type_t type, double loss_rate, unsigned int seed) {
    if (!model) return;
    model->type = type;
    model->loss_rate = loss_rate;
    model->seed = seed;
    srand(seed);
    if (type == LOSS_MODEL_BERNOULLI) {
        // loss_rate já está configurado
    } else if (type == LOSS_MODEL_BIMODAL) {
        model->good_state_loss = 0.01;
        model->bad_state_loss = 0.30;
        model->good_to_bad_prob = 0.05;
        model->bad_to_good_prob = 0.20;
        model->current_state = 0;
    } else if (type == LOSS_MODEL_NONE) {
    }
}

int should_drop_packet(loss_model_t *model) {
    if (!model) return 0;
    if (model->type == LOSS_MODEL_NONE) {
        return 0;
    } else if (model->type == LOSS_MODEL_BERNOULLI) {
        double r = (double)rand() / (double)RAND_MAX;
        return r < model->loss_rate ? 1 : 0;
    } else if (model->type == LOSS_MODEL_BIMODAL) {
        // Transição de estado
        double r = (double)rand() / (double)RAND_MAX;
        if (model->current_state == 0 && r < model->good_to_bad_prob) {
            model->current_state = 1;
        } else if (model->current_state == 1 && r < model->bad_to_good_prob) {
            model->current_state = 0;
        }
        // Decide perda
        double loss = (model->current_state == 0) ? model->good_state_loss : model->bad_state_loss;
        double r2 = (double)rand() / (double)RAND_MAX;
        return r2 < loss ? 1 : 0;
    }
    return 0;
}
