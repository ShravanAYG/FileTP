#include "server_lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

#define MAGIC_REQUEST "NETDISCOVER_REQ"
#define MAGIC_REPLY   "NETDISCOVER_REPLY"

void *udp_discovery_responder(void *arg)
{
	struct client_info *res = arg;

	int sock;
	struct sockaddr_in server, client;
	socklen_t len = sizeof(client);

	char buffer[256];
	char reply[64];

	sock = socket(AF_INET, SOCK_DGRAM, 0);

	memset(&server, 0, sizeof(server));
	server.sin_family = AF_INET;
	server.sin_port = htons(UDP_PORT);
	server.sin_addr.s_addr = INADDR_ANY;

	bind(sock, (struct sockaddr *)&server, sizeof(server));

	int n = recvfrom(sock, buffer, sizeof(buffer) - 1, 0,
			 (struct sockaddr *)&client, &len);
	buffer[n] = '\0';
	if (strcmp(buffer, MAGIC_REQUEST) == 0) {
		sprintf(reply, "%s|%d", MAGIC_REPLY, TCP_PORT);
		sendto(sock, reply, strlen(reply), 0, (struct sockaddr *)&client, len);
		res->port = TCP_PORT;
		res->ip = client.sin_addr;
		res->success = 1;
	}

	close(sock);
	return NULL;
}

int server_start_listen(int port)
{
	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) {
		perror("socket");
		return -1;
	}

	int opt = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	struct sockaddr_in address;
	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = INADDR_ANY;
	address.sin_port = htons(port);

	if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
		perror("bind");
		close(server_fd);
		return -1;
	}

	if (listen(server_fd, 1) < 0) {
		perror("listen");
		close(server_fd);
		return -1;
	}

	return server_fd;
}

int server_accept(int server_fd, struct sockaddr_in *client_addr)
{
	socklen_t addrlen = sizeof(*client_addr);
	int client_fd = accept(server_fd, (struct sockaddr *)client_addr, &addrlen);
	if (client_fd < 0) {
		perror("accept");
		return -1;
	}
	return client_fd;
}
