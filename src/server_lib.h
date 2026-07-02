#ifndef SERVER_LIB_H
#define SERVER_LIB_H

#include <arpa/inet.h>

#define UDP_PORT 50506
#define TCP_PORT 50505

struct client_info {
	int port;
	struct in_addr ip;
	int success;
};

void *udp_discovery_responder(void *arg);
int server_start_listen(int port);
int server_accept(int server_fd, struct sockaddr_in *client_addr);

#endif
