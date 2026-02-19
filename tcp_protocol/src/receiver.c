#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "../include/protocol.h"
#include "../include/utils.h"
#include "../include/loss_model.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>

#define UDP_HEADER_SIZE 8
#define IP_HEADER_SIZE 20
#define HEADER_OFFSET (IP_HEADER_SIZE + UDP_HEADER_SIZE)

#define OUT_FILENAME "received_file.dat"
#define SRC_PORT 9000
#define RECV_BUFFER_SIZE 256

typedef struct {
    packet_t packets[RECV_BUFFER_SIZE];
    int received[RECV_BUFFER_SIZE];
    uint32_t expected_seq;
} recv_buffer_t;

int main(int argc, char **argv) {
                char received_hash[65] = {0};
                int hash_received = 0;
            // Função utilitária para logar buffer em hexadecimal
            void log_hex(const char *prefix, const uint8_t *buf, size_t len) {
                printf("%s", prefix);
                for (size_t i = 0; i < len; ++i) printf("%02X ", buf[i]);
                printf("\n");
            }
        int checksum_errors = 0;
        int checksum_error_limit = 10;
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <porta> [modelo_perda] [taxa_perda] [semente]\n", argv[0]);
        return 1;
    }
    int porta = atoi(argv[1]);
    const char *modelo_perda = (argc > 2) ? argv[2] : "none";
    double taxa_perda = (argc > 3) ? atof(argv[3]) : 0.0;
    uint32_t semente = (argc > 4) ? (uint32_t)atoi(argv[4]) : 12345;

    log_message("Porta: %d\n", porta);
    log_message("Modelo de perda: %s\n", modelo_perda);
    log_message("Taxa de perda: %.2f\n", taxa_perda);
    log_message("Semente: %u\n", semente);

    loss_model_t model;
    loss_model_type_t model_type = LOSS_MODEL_NONE;
    if (strcmp(modelo_perda, "bernoulli") == 0) model_type = LOSS_MODEL_BERNOULLI;
    else if (strcmp(modelo_perda, "bimodal") == 0) model_type = LOSS_MODEL_BIMODAL;
    init_loss_model(&model, model_type, taxa_perda, semente);
    int sock = create_raw_socket();
    if (sock < 0) return 1;

    FILE *fp = fopen(OUT_FILENAME, "wb");
    if (!fp) {
        perror("fopen");
        return 1;
    }

    recv_buffer_t rbuf = {0};
    rbuf.expected_seq = 0;
    struct sockaddr_in src_addr;
    socklen_t addrlen = sizeof(src_addr);
    uint8_t recvbuf[2048];
    uint8_t sendbuf[UDP_HEADER_SIZE + sizeof(protocol_header_t)];
    size_t serialized_len;
    metrics_t metrics;
    init_metrics(&metrics);

    while (1) {
        ssize_t recvd = recvfrom(sock, recvbuf, sizeof(recvbuf), 0, (struct sockaddr *)&src_addr, &addrlen);
        if (recvd < HEADER_OFFSET) continue;
        log_hex("[RECEIVER] Pacote recebido: ", recvbuf, recvd);
        uint16_t dst_port;
        memcpy(&dst_port, recvbuf + IP_HEADER_SIZE + 2, 2);
        dst_port = ntohs(dst_port);
        if (dst_port != porta) continue;
        packet_t pkt;
        if (deserialize_packet(&pkt, recvbuf + HEADER_OFFSET, recvd - HEADER_OFFSET) != 0) continue;
        if (!verify_checksum(&pkt)) {
            if (checksum_errors < checksum_error_limit) {
                log_message("Pacote com checksum inválido descartado\n");
                checksum_errors++;
                if (checksum_errors == checksum_error_limit)
                    log_message("Limite de mensagens de erro de checksum atingido!\n");
            }
            continue;
        }
        if (should_drop_packet(&model)) {
            log_message("Pacote seq=%u descartado pelo modelo de perda\n", pkt.header.seq_num);
            continue;
        }
        log_message("Recebido pacote seq=%u, flags=0x%02X, data_len=%zu\n", pkt.header.seq_num, pkt.header.flags, pkt.data_len);
        if (pkt.header.flags & FLAG_FIN) {
            log_message("Pacote FIN recebido. Encerrando.\n");
            break;
        }
        uint32_t seq = pkt.header.seq_num;
        uint32_t win_start = rbuf.expected_seq;
        uint32_t win_end = rbuf.expected_seq + RECV_BUFFER_SIZE - 1;
        if (seq < win_start) {
            log_message("Pacote duplicado seq=%u\n", seq);
        } else if (seq > win_end) {
            log_message("Pacote fora da janela seq=%u ignorado\n", seq);
            continue;
        } else {
            int idx = seq % RECV_BUFFER_SIZE;
            if (!rbuf.received[idx]) {
                memcpy(&rbuf.packets[idx], &pkt, sizeof(packet_t));
                rbuf.received[idx] = 1;
                log_message("Pacote armazenado no buffer: seq=%u\n", seq);
            } else {
                log_message("Pacote duplicado no buffer: seq=%u\n", seq);
            }
        }
        // Entrega em ordem
        int delivered = 0;
        while (rbuf.received[rbuf.expected_seq % RECV_BUFFER_SIZE]) {
            int idx = rbuf.expected_seq % RECV_BUFFER_SIZE;
            packet_t *p = &rbuf.packets[idx];
            if (p->header.flags == 0x80) {
                // Pacote de hash SHA-256
                memcpy(received_hash, p->data, p->data_len);
                received_hash[p->data_len] = '\0';
                log_message("Hash SHA-256 recebido: %s\n", received_hash);
                rbuf.received[idx] = 0;
                rbuf.expected_seq++;
                delivered = 1;
                hash_received = 1;
                continue;
            }
            if (p->header.flags & FLAG_FIN) {
                log_message("Pacote FIN recebido em ordem. Encerrando.\n");
                rbuf.received[idx] = 0;
                break;
            }
            fwrite(p->data, 1, p->data_len, fp);
            metrics.bytes_transferred += p->data_len;
            metrics.packets_received++;
            rbuf.received[idx] = 0;
            rbuf.expected_seq++;
            delivered = 1;
        }
        if (delivered) {
            log_message("Pacotes entregues até seq=%u\n", rbuf.expected_seq-1);
        }
        // Enviar ACK cumulativo
        packet_t ack_pkt;
        create_packet(&ack_pkt, 0, FLAG_ACK, NULL, 0);
        ack_pkt.header.ack_num = rbuf.expected_seq - 1;
        serialize_packet(&ack_pkt, sendbuf + UDP_HEADER_SIZE, &serialized_len);
        // Montar header UDP
        memset(sendbuf, 0, UDP_HEADER_SIZE);
        *(uint16_t *)(sendbuf+0) = htons(porta);
        *(uint16_t *)(sendbuf+2) = htons(SRC_PORT);
        *(uint16_t *)(sendbuf+4) = htons(UDP_HEADER_SIZE + serialized_len);
        *(uint16_t *)(sendbuf+6) = 0;
        sendto(sock, sendbuf, UDP_HEADER_SIZE + serialized_len, 0, (struct sockaddr *)&src_addr, addrlen);
        log_message("ACK enviado: ack_num=%u\n", rbuf.expected_seq - 1);
    }
    fclose(fp);
    // Calcular SHA-256 do arquivo recebido
    char hash_str[65] = {0};
    FILE *phash = popen("sha256sum '" OUT_FILENAME "'", "r");
    if (phash) {
        if (fscanf(phash, "%64s", hash_str) == 1) {
            printf("SHA-256 do arquivo recebido: %s\n", hash_str);
        }
        pclose(phash);
    }
    // Comparar hashes
    if (hash_received && strlen(received_hash) == 64) {
        if (strncmp(hash_str, received_hash, 64) == 0) {
            printf("STATUS: MATCH (SUCESSO)\n");
        } else {
            printf("STATUS: MISMATCH (FALHA)\n");
        }
    } else {
        printf("STATUS: HASH NÃO RECEBIDO\n");
    }
    gettimeofday(&metrics.end_time, NULL);
    print_metrics(&metrics);
    return 0;
}
