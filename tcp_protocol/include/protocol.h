#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <sys/types.h>

// Constantes do protocolo
#define MAX_PACKET_SIZE 1024
#define MAX_DATA_SIZE 1000
#define HEADER_SIZE 24
#define WINDOW_SIZE 10
#define TIMEOUT_MS 1000
#define MAX_RETRIES 5

// Flags do protocolo
#define FLAG_SYN 0x01
#define FLAG_ACK 0x02
#define FLAG_FIN 0x04
#define FLAG_DATA 0x08

// Estrutura do cabeçalho do protocolo
typedef struct {
    uint32_t seq_num;        // Número de sequência
    uint32_t ack_num;        // Número de ACK
    uint16_t window_size;    // Tamanho da janela
    uint16_t checksum;       // Checksum
    uint8_t flags;           // Flags (SYN, ACK, FIN, DATA)
    uint8_t reserved[7];     // Reservado para expansão
} protocol_header_t;

// Estrutura do pacote completo
typedef struct {
    protocol_header_t header;
    uint8_t data[MAX_DATA_SIZE];
    size_t data_len;
} packet_t;

// Funções do protocolo
uint16_t calculate_checksum(const void *data, size_t len);
int verify_checksum(const packet_t *packet);
void create_packet(packet_t *packet, uint32_t seq_num, uint8_t flags, 
                   const uint8_t *data, size_t data_len);
int serialize_packet(const packet_t *packet, uint8_t *buffer, size_t *len);
int deserialize_packet(packet_t *packet, const uint8_t *buffer, size_t len);

#endif
