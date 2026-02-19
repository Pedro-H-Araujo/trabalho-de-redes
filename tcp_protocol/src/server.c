#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "../include/protocol.h"

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    int sock;
    char buffer[MAX_PACKET_SIZE];
    packet_t packet;

    sock = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if(sock < 0) {
        perror("socket");
        exit(-1);
    }

    struct sockaddr_in src_addr;
    socklen_t addrlen = sizeof(src_addr);
    while(1) {
        ssize_t len = recvfrom(sock, buffer, sizeof(buffer), 0, (struct sockaddr *)&src_addr, &addrlen);
        if(len <= 0)
            continue;

        if(deserialize_packet(&packet, (const uint8_t *)buffer, len) == 0) {
            printf("Recebido: %zu bytes | Dados: %.*s\n", len, (int)packet.data_len, packet.data);
            // Envia ACK de volta
            if (packet.header.flags & FLAG_DATA) {
                packet_t ack_pkt;
                create_packet(&ack_pkt, 0, FLAG_ACK, NULL, 0);
                // Corrigir: serializar ack_num em network order
                ack_pkt.header.ack_num = htonl(packet.header.seq_num + 1);
                size_t ack_len;
                uint8_t ack_buf[sizeof(protocol_header_t) + 8];
                serialize_packet(&ack_pkt, ack_buf, &ack_len);

                // Monta header UDP
                uint8_t udp_buf[8 + sizeof(protocol_header_t) + 8];
                // Porta origem: mesma do destino do sender (9001), destino: SRC_PORT do sender (9000)
                *(uint16_t *)(udp_buf+0) = htons(9001);
                *(uint16_t *)(udp_buf+2) = htons(9000);
                *(uint16_t *)(udp_buf+4) = htons(8 + ack_len);
                *(uint16_t *)(udp_buf+6) = 0;
                memcpy(udp_buf + 8, ack_buf, ack_len);

                sendto(sock, udp_buf, 8 + ack_len, 0, (struct sockaddr *)&src_addr, addrlen);
            }
        } else {
            printf("Pacote inválido recebido.\n");
        }
    }
    return 0;
}
