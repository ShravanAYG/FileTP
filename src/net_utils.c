#include "net_utils.h"
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

int write_all(int fd, const void *buf, size_t n)
{
	size_t total = 0;
	const char *p = buf;
	while (total < n) {
		ssize_t ret = write(fd, p + total, n - total);
		if (ret <= 0) return -1;
		total += ret;
	}
	return 0;
}

int read_all(int fd, void *buf, size_t n)
{
	size_t total = 0;
	char *p = buf;
	while (total < n) {
		ssize_t ret = read(fd, p + total, n - total);
		if (ret < 0) return -1;
		if (ret == 0) return 0; // EOF
		total += ret;
	}
	return total;
}

int send_packet(int fd, uint32_t type, const void *payload, uint32_t length)
{
	uint32_t header[2];
	header[0] = htonl(type);
	header[1] = htonl(length);
	if (write_all(fd, header, sizeof(header)) < 0) return -1;
	if (length > 0 && payload) {
		if (write_all(fd, payload, length) < 0) return -1;
	}
	return 0;
}

int recv_packet(int fd, uint32_t *type, void *payload, uint32_t *length)
{
	uint32_t header[2];
	int ret = read_all(fd, header, sizeof(header));
	if (ret <= 0) return ret;
	*type = ntohl(header[0]);
	*length = ntohl(header[1]);
	if (*length > MAX_PAYLOAD_SIZE) return -1; // Protocol error
	if (*length > 0) {
		int r = read_all(fd, payload, *length);
		if (r != (int)*length) return -1;
	}
	return 1;
}
