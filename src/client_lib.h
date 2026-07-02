#ifndef CLIENT_LIB_H
#define CLIENT_LIB_H

#include <arpa/inet.h>

#define UDP_PORT 50506

struct server_info {
	int port;
	struct in_addr ip;
	int success;
	volatile int reset_requested;
};

void *discover_server(void *arg);
int client_connect(struct in_addr ip, int port);

#endif
