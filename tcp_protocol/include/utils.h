#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>
#include <sys/time.h>

// Estrutura para métricas
typedef struct {
    uint64_t packets_sent;
    uint64_t packets_received;
    uint64_t packets_retransmitted;
    uint64_t acks_received;
    uint64_t bytes_transferred;
    struct timeval start_time;
    struct timeval end_time;
} metrics_t;

// Funções utilitárias
void init_metrics(metrics_t *metrics);
void print_metrics(const metrics_t *metrics);
double get_elapsed_time(const struct timeval *start, const struct timeval *end);
void log_message(const char *format, ...);
int create_raw_socket(void);
int set_socket_timeout(int sockfd, int timeout_ms);

#endif
