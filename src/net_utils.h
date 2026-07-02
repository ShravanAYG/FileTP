#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <stdint.h>
#include <stddef.h>

#define PKT_FILE_META 2
#define PKT_FILE_DATA 3
#define PKT_FILE_EOF 4

#define MAX_PAYLOAD_SIZE 1024

int write_all(int fd, const void *buf, size_t n);
int read_all(int fd, void *buf, size_t n);
int send_packet(int fd, uint32_t type, const void *payload, uint32_t length);
int recv_packet(int fd, uint32_t *type, void *payload, uint32_t *length);

#endif
