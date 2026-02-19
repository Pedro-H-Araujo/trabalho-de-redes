#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include <stdio.h>
#include <stdint.h>

// Função utilitária para logar buffer em hexadecimal
void log_hex(const char *prefix, const uint8_t *buf, size_t len) {
    printf("%s", prefix);
    for (size_t i = 0; i < len; ++i) printf("%02X ", buf[i]);
    printf("\n");
}
#include "../include/protocol.h"
#include "../include/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/select.h>


#define SRC_PORT 9000
#define UDP_HEADER_SIZE 8
#define MAX_RETRIES 5
#define TIMEOUT_SEC 2

#ifndef WINDOW_SIZE
#define WINDOW_SIZE 10
#endif

typedef struct {
    packet_t packets[WINDOW_SIZE];
    uint8_t serialized[WINDOW_SIZE][MAX_PACKET_SIZE + UDP_HEADER_SIZE];
    size_t serialized_len[WINDOW_SIZE];
    int acked[WINDOW_SIZE];
    struct timeval sent_time[WINDOW_SIZE];
    uint32_t base;
    uint32_t next_seq;
    uint32_t total_packets;
} sliding_window_t;

static void build_udp_header(uint8_t *buf, uint16_t src_port, uint16_t dst_port, uint16_t len) {
    // Função utilitária para logar buffer em hexadecimal
    void log_hex(const char *prefix, const uint8_t *buf, size_t len) {
        printf("%s", prefix);
        for (size_t i = 0; i < len; ++i) printf("%02X ", buf[i]);
        printf("\n");
    }
    // src_port, dst_port, length, checksum (0)
    *(uint16_t *)(buf+0) = htons(src_port);
    *(uint16_t *)(buf+2) = htons(dst_port);
    *(uint16_t *)(buf+4) = htons(len);
    *(uint16_t *)(buf+6) = 0;
}

int main(int argc, char **argv) {
    const char *filename = argv[3];
    // Calcular SHA-256 do arquivo original
    char hash_str[65] = {0};
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "sha256sum '%s'", filename);
    FILE *phash = popen(cmd, "r");
    if (phash) {
        if (fscanf(phash, "%64s", hash_str) == 1) {
            hash_str[64] = '\0'; // Garante terminação
            printf("SHA-256 do arquivo original: %s\n", hash_str);
        }
        pclose(phash);
    }

    int window_size = WINDOW_SIZE;
    if (argc < 4 || argc > 5) {
        fprintf(stderr, "Uso: %s <ip_destino> <porta> <arquivo> [window_size]\n", argv[0]);
        return 1;
    }
    const char *ip_dest = argv[1];
    int dst_port = atoi(argv[2]);
    if (argc == 5) {
        window_size = atoi(argv[4]);
        if (window_size < 1 || window_size > WINDOW_SIZE) {
            fprintf(stderr, "window_size deve ser entre 1 e %d\n", WINDOW_SIZE);
            return 1;
        }
    }
    log_message("Janela deslizante: %d\n", window_size);

    log_message("Destino: %s\n", ip_dest);
    log_message("Porta destino: %d\n", dst_port);
    log_message("Arquivo: %s\n", filename);

    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("fopen");
        return 1;
    }
    fseek(fp, 0, SEEK_END);
    long filesize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    int num_packets = (filesize + MAX_DATA_SIZE - 1) / MAX_DATA_SIZE;
    log_message("Tamanho do arquivo: %ld bytes\n", filesize);
    log_message("Número de pacotes: %d\n", num_packets);

    int sock = create_raw_socket();
    if (sock < 0) return 1;

    struct sockaddr_in dest;
    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_port = htons(dst_port);
    inet_pton(AF_INET, ip_dest, &dest.sin_addr);

    metrics_t metrics;
    init_metrics(&metrics);

    // --- Sliding window ---
    sliding_window_t win = {0};
    win.base = 0;
    win.next_seq = 0;
    win.total_packets = num_packets;
    int finished = 0;
    uint8_t recvbuf[2048];
    int attempts[WINDOW_SIZE] = {0};

    // Pré-carrega todos os pacotes no buffer da janela
    for (uint32_t i = 0; i < num_packets; ++i) {
        size_t n = fread(win.packets[i % window_size].data, 1, MAX_DATA_SIZE, fp);
        create_packet(&win.packets[i % window_size], i, FLAG_DATA, win.packets[i % window_size].data, n);
        serialize_packet(&win.packets[i % window_size], win.serialized[i % window_size] + UDP_HEADER_SIZE, &win.serialized_len[i % window_size]);
        build_udp_header(win.serialized[i % window_size], SRC_PORT, dst_port, UDP_HEADER_SIZE + win.serialized_len[i % window_size]);
        win.acked[i % window_size] = 0;
        if ((i+1) % 1000 == 0 || i+1 == num_packets) {
            printf("[SENDER] Progresso: %u/%d pacotes preparados\n", i+1, num_packets);
        }
    }
    // Envia pacote especial com o hash SHA-256 (64 bytes exatos)
    packet_t hash_pkt;
    memset(&hash_pkt, 0, sizeof(hash_pkt));
    size_t hash_data_len = 64;
    create_packet(&hash_pkt, num_packets, 0x80, (const uint8_t*)hash_str, hash_data_len);
    size_t hash_len;
    serialize_packet(&hash_pkt, win.serialized[num_packets % window_size] + UDP_HEADER_SIZE, &hash_len);
    build_udp_header(win.serialized[num_packets % window_size], SRC_PORT, dst_port, UDP_HEADER_SIZE + hash_len);
    win.acked[num_packets % window_size] = 0;
    win.packets[num_packets % window_size] = hash_pkt;
    win.serialized_len[num_packets % window_size] = hash_len;
    win.total_packets++;
    fclose(fp);

    while (win.base < win.total_packets && !finished) {
        // Envia todos os pacotes possíveis na janela
        while (win.next_seq < win.base + window_size && win.next_seq < win.total_packets) {
            if (!win.acked[win.next_seq % window_size]) {
                log_hex("[SENDER] Enviando pacote: ", win.serialized[win.next_seq % window_size], UDP_HEADER_SIZE + win.serialized_len[win.next_seq % window_size]);
                ssize_t sent = sendto(sock, win.serialized[win.next_seq % window_size], UDP_HEADER_SIZE + win.serialized_len[win.next_seq % window_size], 0, (struct sockaddr *)&dest, sizeof(dest));
                log_message("sendto retornou: %zd (seq=%u)\n", sent, win.next_seq);
                gettimeofday(&win.sent_time[win.next_seq % window_size], NULL);
                metrics.packets_sent++;
                attempts[win.next_seq % window_size]++;
            }
            win.next_seq++;
        }

        // Espera ACKs
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(sock, &fds);
        struct timeval tv = {TIMEOUT_SEC, 0};
        int rv = select(sock+1, &fds, NULL, NULL, &tv);
        if (rv > 0 && FD_ISSET(sock, &fds)) {
            ssize_t recvd = recvfrom(sock, recvbuf, sizeof(recvbuf), 0, NULL, NULL);
            if (recvd > 28) {
                packet_t ack_pkt;
                deserialize_packet(&ack_pkt, recvbuf + 28, recvd - 28);
                log_message("ACK recebido: flags=0x%02X, ack_num=%u\n", ack_pkt.header.flags, ack_pkt.header.ack_num);
                if (ack_pkt.header.flags & FLAG_ACK) {
                    uint32_t ack = ack_pkt.header.ack_num;
                    if (ack >= win.base && ack < win.base + window_size) {
                        for (uint32_t i = win.base; i <= ack && i < win.total_packets; ++i) {
                            win.acked[i % window_size] = 1;
                        }
                        win.base = ack + 1;
                        metrics.acks_received++;
                    }
                }
            }
        } else {
            // Timeout: retransmite todos os não confirmados na janela
            log_message("Timeout! Retransmitindo janela [%u-%u]\n", win.base, win.base + window_size - 1);
            for (uint32_t i = win.base; i < win.base + window_size && i < win.total_packets; ++i) {
                if (!win.acked[i % window_size]) {
                    log_hex("[SENDER] Retransmitindo: ", win.serialized[i % window_size], UDP_HEADER_SIZE + win.serialized_len[i % window_size]);
                    ssize_t sent = sendto(sock, win.serialized[i % window_size], UDP_HEADER_SIZE + win.serialized_len[i % window_size], 0, (struct sockaddr *)&dest, sizeof(dest));
                    log_message("Retransmitido seq=%u, sendto retornou: %zd\n", i, sent);
                    metrics.packets_retransmitted++;
                }
            }
        }
    }
    // Envia pacote FIN
    packet_t fin_pkt;
    size_t serialized_len;
    create_packet(&fin_pkt, win.total_packets, FLAG_FIN, NULL, 0);
    log_message("Pacote FIN criado: seq=%u\n", win.total_packets);
    serialize_packet(&fin_pkt, win.serialized[0] + UDP_HEADER_SIZE, &serialized_len);
    build_udp_header(win.serialized[0], SRC_PORT, dst_port, UDP_HEADER_SIZE + serialized_len);
    ssize_t sent_fin = sendto(sock, win.serialized[0], UDP_HEADER_SIZE + serialized_len, 0, (struct sockaddr *)&dest, sizeof(dest));
    log_message("sendto FIN retornou: %zd\n", sent_fin);
    log_message("Enviado pacote FIN\n");
    gettimeofday(&metrics.end_time, NULL);
    print_metrics(&metrics);
    close(sock);
    return 0;
}
