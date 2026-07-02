#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <poll.h>
#include <fcntl.h>

#define MAGIC_REQUEST "NETDISCOVER_REQ"
#define MAGIC_REPLY   "NETDISCOVER_REPLY"

#define UDP_PORT 50506

struct server_info {
	int port;
	struct in_addr ip;
	int success;
	volatile int reset_requested;
};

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

	// Send initial broadcast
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

	struct server_info res = { 0 };

	pthread_create(&tid, NULL, discover_server, &res);

	int count = 0;
	struct pollfd stdin_pfd;
	stdin_pfd.fd = STDIN_FILENO;
	stdin_pfd.events = POLLIN;

	while (res.success != 1 && count < 20) {
		printf("Searching for server... (Press 'r' + Enter to reset)\n");
		for (int i = 0; i < 10 && res.success != 1; i++) {
			int ret = poll(&stdin_pfd, 1, 100); // Poll stdin for 100ms
			if (ret > 0 && (stdin_pfd.revents & POLLIN)) {
				char c;
				if (read(STDIN_FILENO, &c, 1) > 0) {
					if (c == 'r' || c == 'R') {
						res.reset_requested = 1;
						printf("\nReset requested! Re-sending broadcast...\n");
						// Flush remaining stdin input
						int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
						fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);
						char flush_buf[100];
						while (read(STDIN_FILENO, flush_buf, sizeof(flush_buf)) > 0);
						fcntl(STDIN_FILENO, F_SETFL, flags);
					}
				}
			}
		}
		count++;
	}

	pthread_join(tid, NULL);

	if (res.success) {
		printf("Server found: %s:%d\n", inet_ntoa(res.ip), res.port);

		int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
		if (sock_fd < 0) {
			perror("socket");
			return 1;
		}

		struct sockaddr_in serv_addr;
		memset(&serv_addr, 0, sizeof(serv_addr));
		serv_addr.sin_family = AF_INET;
		serv_addr.sin_port = htons(res.port);
		serv_addr.sin_addr = res.ip;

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
			return 1;
		}

		printf("Connected to server. Ready for two-way communication.\n");

		start_communication(sock_fd);

		close(sock_fd);
	} else {
		printf("Server not found\n");
	}

	return 0;
}
