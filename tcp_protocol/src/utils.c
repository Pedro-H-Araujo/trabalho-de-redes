
#include "../include/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

void init_metrics(metrics_t *metrics) {
    if (!metrics) return;
    memset(metrics, 0, sizeof(metrics_t));
    gettimeofday(&metrics->start_time, NULL);
}

double get_elapsed_time(const struct timeval *start, const struct timeval *end) {
    if (!start || !end) return 0.0;
    double s = (double)(end->tv_sec - start->tv_sec);
    double us = (double)(end->tv_usec - start->tv_usec) / 1e6;
    return s + us;
}

void print_metrics(const metrics_t *metrics) {
    if (!metrics) return;
    double total_time = get_elapsed_time(&metrics->start_time, &metrics->end_time);
    double throughput = (total_time > 0) ? ((metrics->bytes_transferred * 8.0) / (total_time * 1e6)) : 0.0;
    double retrans_rate = (metrics->packets_sent > 0) ? (100.0 * metrics->packets_retransmitted / metrics->packets_sent) : 0.0;
    printf("--- Métricas ---\n");
    // Exibir hashes se disponíveis (opcional, pois já são impressos no sender/receiver)
    printf("Pacotes enviados: %llu\n", (unsigned long long)metrics->packets_sent);
    printf("Pacotes recebidos: %llu\n", (unsigned long long)metrics->packets_received);
    printf("Pacotes retransmitidos: %llu\n", (unsigned long long)metrics->packets_retransmitted);
    printf("ACKs recebidos: %llu\n", (unsigned long long)metrics->acks_received);
    printf("Bytes transferidos: %llu\n", (unsigned long long)metrics->bytes_transferred);
    printf("Tempo total: %.3f s\n", total_time);
    printf("Vazão: %.3f Mbps\n", throughput);
    printf("Taxa de retransmissão: %.2f %%\n", retrans_rate);
}

void log_message(const char *format, ...) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm *tm_info = localtime(&tv.tv_sec);
    char timebuf[32];
    snprintf(timebuf, sizeof(timebuf), "%02d:%02d:%02d.%03ld", tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec, tv.tv_usec/1000);
    printf("[%s] ", timebuf);
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
}

int create_raw_socket(void) {
    int sock = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if (sock < 0) {
        perror("socket (RAW UDP)");
        return -1;
    }
    return sock;
}

int set_socket_timeout(int sockfd, int timeout_ms) {
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
        perror("setsockopt (SO_RCVTIMEO)");
        return -1;
    }
    return 0;
}
