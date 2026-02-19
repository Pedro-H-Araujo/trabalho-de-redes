
#include "../include/protocol.h"
#include <string.h>
#include <arpa/inet.h>
#include <stddef.h>

// 1. Checksum de 16 bits (Internet checksum) sobre header (exceto checksum) + dados
uint16_t calculate_checksum(const void *data, size_t len) {
    uint32_t sum = 0;
    const uint16_t *ptr = (const uint16_t *)data;
    while (len > 1) {
        sum += *ptr++;
        if (sum & 0x10000) sum = (sum & 0xFFFF) + 1;
        len -= 2;
    }
    if (len > 0) {
        sum += *((const uint8_t *)ptr);
    }
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (uint16_t)~sum;
}

// 2. Verifica se o checksum do pacote está correto
int verify_checksum(const packet_t *packet) {
    // Serializa header (com checksum=0) + dados
    protocol_header_t header = packet->header;
    uint16_t original = header.checksum;
    header.checksum = 0;
    uint8_t temp[sizeof(protocol_header_t) + MAX_DATA_SIZE];
    memcpy(temp, &header, sizeof(protocol_header_t));
    memcpy(temp + sizeof(protocol_header_t), packet->data, packet->data_len);
    uint16_t calc = calculate_checksum(temp, sizeof(protocol_header_t) + packet->data_len);
    return (original == calc);
}

// 3. Preenche um packet_t e calcula o checksum
void create_packet(packet_t *packet, uint32_t seq_num, uint8_t flags, const uint8_t *data, size_t data_len) {
    memset(packet, 0, sizeof(packet_t));
    packet->header.seq_num = htonl(seq_num);
    packet->header.ack_num = 0;
    packet->header.window_size = htons(WINDOW_SIZE);
    packet->header.flags = flags;
    packet->header.checksum = 0;
    memcpy(packet->data, data, data_len);
    packet->data_len = data_len;
    // Serializa header (com checksum=0) + dados para calcular checksum
    uint8_t temp[sizeof(protocol_header_t) + MAX_DATA_SIZE];
    memcpy(temp, &packet->header, sizeof(protocol_header_t));
    memcpy(temp + sizeof(protocol_header_t), packet->data, data_len);
    packet->header.checksum = calculate_checksum(temp, sizeof(protocol_header_t) + data_len);
}

// 4. Serializa packet_t para buffer de bytes (header serializado + dados)
int serialize_packet(const packet_t *packet, uint8_t *buffer, size_t *len) {
    if (!packet || !buffer || !len) return -1;
    protocol_header_t net_header = packet->header;
    // Converter campos para network order
    net_header.seq_num = htonl(ntohl(packet->header.seq_num));
    net_header.ack_num = htonl(ntohl(packet->header.ack_num));
    net_header.window_size = htons(ntohs(packet->header.window_size));
    net_header.checksum = htons(packet->header.checksum);
    memcpy(buffer, &net_header, sizeof(protocol_header_t));
    memcpy(buffer + sizeof(protocol_header_t), packet->data, packet->data_len);
    *len = sizeof(protocol_header_t) + packet->data_len;
    return 0;
}

// 5. Desserializa buffer de bytes para packet_t
int deserialize_packet(packet_t *packet, const uint8_t *buffer, size_t len) {
    if (!packet || !buffer || len < sizeof(protocol_header_t)) return -1;
    memcpy(&packet->header, buffer, sizeof(protocol_header_t));
    // Converter campos para host order
    packet->header.seq_num = ntohl(packet->header.seq_num);
    packet->header.ack_num = ntohl(packet->header.ack_num);
    packet->header.window_size = ntohs(packet->header.window_size);
    packet->header.checksum = ntohs(packet->header.checksum);
    packet->header.flags = buffer[16];
    memcpy(packet->header.reserved, buffer + 17, 7);
    size_t data_len = len > sizeof(protocol_header_t) ? len - sizeof(protocol_header_t) : 0;
    memcpy(packet->data, buffer + sizeof(protocol_header_t), data_len);
    packet->data_len = data_len;
    return 0;
}
