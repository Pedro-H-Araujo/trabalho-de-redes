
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
    struct sockaddr_in sock_dst;
    packet_t packet;
    size_t serialized_len;

    memset(&sock_dst, 0, sizeof(sock_dst));
    sock_dst.sin_family = AF_INET;
    sock_dst.sin_port = htons(12345); // Porta de destino
    inet_pton(AF_INET, "127.0.0.1", &sock_dst.sin_addr); // IP de destino

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if(sock < 0) {
        perror("socket");
        exit(-1);
    }

    // Preencher dados do pacote
    const char *msg = "Hello, servidor!";
    create_packet(&packet, 1, FLAG_DATA, (const uint8_t *)msg, strlen(msg));

    // Serializar pacote
    if(serialize_packet(&packet, (uint8_t *)buffer, &serialized_len) < 0) {
        fprintf(stderr, "Erro ao serializar pacote\n");
        exit(-1);
    }

    // int one = 1;
    // setsockopt(sock, IPPROTO_IP, IP_HDRINCL, &one, sizeof(one));

    if(sendto(sock, buffer, serialized_len, 0, (struct sockaddr *) &sock_dst, sizeof(sock_dst)) < 0) {
        perror("sendto");
        exit(-1);
    }

    printf("Mensagem enviada.\n");
    close(sock);
    return 0;
}
