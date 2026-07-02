#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <poll.h>

#define MAGIC_REQUEST "NETDISCOVER_REQ"
#define MAGIC_REPLY   "NETDISCOVER_REPLY"

#define UDP_PORT 50506
#define TCP_PORT 50505

struct client_info {
	int port;
	struct in_addr ip;
	int success;
};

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

void start_communication(int sock_fd)
{
	struct pollfd fds[2];
	fds[0].fd = STDIN_FILENO;
	fds[0].events = POLLIN;
	fds[1].fd = sock_fd;
	fds[1].events = POLLIN;

	char buffer[1024];

	while (1) {
		int ret = poll(fds, 2, -1);
		if (ret < 0) {
			perror("poll");
			break;
		}

		if (fds[0].fd != -1 && (fds[0].revents & POLLIN)) {
			int n = read(STDIN_FILENO, buffer, sizeof(buffer));
			if (n < 0) {
				perror("read stdin");
				break;
			} else if (n == 0) {
				// EOF on stdin
				shutdown(sock_fd, SHUT_WR);
				fds[0].fd = -1;
			} else {
				if (send(sock_fd, buffer, n, 0) < 0) {
					perror("send");
					break;
				}
			}
		}

		if (fds[1].revents & POLLIN) {
			int n = recv(sock_fd, buffer, sizeof(buffer), 0);
			if (n < 0) {
				perror("recv");
				break;
			} else if (n == 0) {
				printf("\nConnection closed by peer.\n");
				break;
			} else {
				if (write(STDOUT_FILENO, buffer, n) < 0) {
					perror("write stdout");
					break;
				}
			}
		}

		if (fds[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
			printf("\nSocket closed/error.\n");
			break;
		}

		if (fds[0].fd != -1 && (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL))) {
			fds[0].fd = -1;
		}
	}
}

int main(void)
{
	pthread_t tid;
	struct client_info res = { 0 };
	pthread_create(&tid, NULL, udp_discovery_responder, &res);

	/* Do other work here while discovery waits */

	int count = 0;
	while (res.success != 1 && count < 2000) {
		if (count % 20 == 0) {
			printf("Searching for a client..\n");
		}
		usleep(100000);
		count++;
	}

	pthread_join(tid, NULL);

	if (res.success) {
		printf("Client found: %s:%d\n", inet_ntoa(res.ip), res.port);

		int server_fd = socket(AF_INET, SOCK_STREAM, 0);
		if (server_fd < 0) {
			perror("socket");
			return 1;
		}

		int opt = 1;
		setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

		struct sockaddr_in address;
		memset(&address, 0, sizeof(address));
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = INADDR_ANY;
		address.sin_port = htons(TCP_PORT);

		if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
			perror("bind");
			close(server_fd);
			return 1;
		}

		if (listen(server_fd, 1) < 0) {
			perror("listen");
			close(server_fd);
			return 1;
		}

		printf("Waiting for TCP connection on port %d...\n", TCP_PORT);
		struct sockaddr_in client_addr;
		socklen_t addrlen = sizeof(client_addr);
		int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addrlen);
		if (client_fd < 0) {
			perror("accept");
			close(server_fd);
			return 1;
		}

		printf("TCP connection accepted from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

		start_communication(client_fd);

		close(client_fd);
		close(server_fd);
	} else {
		printf("No clients found\n");
	}

	return 0;
}
