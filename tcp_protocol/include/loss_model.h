#ifndef LOSS_MODEL_H
#define LOSS_MODEL_H

#include <stdint.h>

//tipos de modelo de perda
typedef enum {
    LOSS_MODEL_NONE,
    LOSS_MODEL_BERNOULLI,
    LOSS_MODEL_BIMODAL
} loss_model_type_t;


typedef struct {
    loss_model_type_t type;
    double loss_rate;
    uint32_t seed;
    // Para modelo bimodal

    // ...existing code...
    double good_state_loss;
    double bad_state_loss;
    double good_to_bad_prob;
    double bad_to_good_prob;
    int current_state; // 0 = bom, 1 = ruim
} loss_model_t;


//função do modelo de perda
void init_loss_model(loss_model_t *model, loss_model_type_t type, double loss_rate, uint32_t seed);

int should_drop_packet(loss_model_t *model);

#endif // LOSS_MODEL_H
