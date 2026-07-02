#include "client_lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <poll.h>

#define MAGIC_REQUEST "NETDISCOVER_REQ"
#define MAGIC_REPLY   "NETDISCOVER_REPLY"

void *discover_server(void *arg)
{
	struct server_info *res = arg;

	int sock;
	struct sockaddr_in broadcast, server;
	socklen_t len = sizeof(server);

	char buffer[256];

	sock = socket(AF_INET, SOCK_DGRAM, 0);

	int yes = 1;
	setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));

	struct timeval tv;
	tv.tv_sec = 0;
	tv.tv_usec = 100000; // 100ms timeout
	setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

	memset(&broadcast, 0, sizeof(broadcast));
	broadcast.sin_family = AF_INET;
	broadcast.sin_port = htons(UDP_PORT);
	broadcast.sin_addr.s_addr = INADDR_BROADCAST;

	sendto(sock, MAGIC_REQUEST, strlen(MAGIC_REQUEST), 0, (struct sockaddr *)&broadcast, sizeof(broadcast));

	while (!res->success) {
		if (res->reset_requested) {
			res->reset_requested = 0;
			sendto(sock, MAGIC_REQUEST, strlen(MAGIC_REQUEST), 0, (struct sockaddr *)&broadcast, sizeof(broadcast));
		}

		int n = recvfrom(sock,
				 buffer,
				 sizeof(buffer) - 1,
				 0,
				 (struct sockaddr *)&server,
				 &len);

		if (n > 0) {
			buffer[n] = '\0';
			if (strcmp(buffer, MAGIC_REPLY "|50505") == 0) {
				res->port = 50505;
				res->ip = server.sin_addr;
				res->success = 1;
			}
		}
	}

	close(sock);
	return NULL;
}

int client_connect(struct in_addr ip, int port)
{
	int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (sock_fd < 0) {
		perror("socket");
		return -1;
	}

	struct sockaddr_in serv_addr;
	memset(&serv_addr, 0, sizeof(serv_addr));
	serv_addr.sin_family = AF_INET;
	serv_addr.sin_port = htons(port);
	serv_addr.sin_addr = ip;

	printf("Connecting to TCP server...\n");
	int connected = 0;
	for (int i = 0; i < 20; i++) {
		if (connect(sock_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) == 0) {
			connected = 1;
			break;
		}
		usleep(100000);
	}

	if (!connected) {
		perror("connect");
		close(sock_fd);
		return -1;
	}

	return sock_fd;
}
