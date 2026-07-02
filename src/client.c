#include "client_lib.h"
#include "file_transfer.h"
#include "net_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <poll.h>
#include <fcntl.h>

int main(int argc, char *argv[])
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

		int sock_fd = client_connect(res.ip, res.port);
		if (sock_fd < 0) {
			return 1;
		}

		printf("Connected to server.\n");

		// Send file if specified
		if (argc > 1) {
			send_file(sock_fd, argv[1]);
		}

		// Check if the peer is also sending a file
		struct pollfd pfd = { .fd = sock_fd, .events = POLLIN };
		int ret = poll(&pfd, 1, 2000); // Wait up to 2s for incoming data
		if (ret > 0 && (pfd.revents & POLLIN)) {
			uint32_t type;
			uint32_t length;
			char buffer[MAX_PAYLOAD_SIZE];
			int r = recv_packet(sock_fd, &type, buffer, &length);
			if (r > 0 && type == PKT_FILE_META) {
				handle_file_receive(sock_fd, (struct file_metadata *)buffer);
			}
		} else if (argc <= 1) {
			printf("No file received from server.\n");
		}

		close(sock_fd);
	} else {
		printf("Server not found\n");
	}

	return 0;
}
