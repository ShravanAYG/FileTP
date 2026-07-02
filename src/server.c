#include "server_lib.h"
#include "file_transfer.h"
#include "net_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <poll.h>

int main(int argc, char *argv[])
{
	pthread_t tid;
	struct client_info res = { 0 };
	pthread_create(&tid, NULL, udp_discovery_responder, &res);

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

		int server_fd = server_start_listen(TCP_PORT);
		if (server_fd < 0) {
			return 1;
		}

		printf("Waiting for TCP connection on port %d...\n", TCP_PORT);
		struct sockaddr_in client_addr;
		int client_fd = server_accept(server_fd, &client_addr);
		if (client_fd < 0) {
			close(server_fd);
			return 1;
		}

		printf("TCP connection accepted from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

		// Send file if specified
		if (argc > 1) {
			send_file(client_fd, argv[1]);
		}

		// Check if the peer is also sending a file
		struct pollfd pfd = { .fd = client_fd, .events = POLLIN };
		int ret = poll(&pfd, 1, 2000); // Wait up to 2s for incoming data
		if (ret > 0 && (pfd.revents & POLLIN)) {
			uint32_t type;
			uint32_t length;
			char buffer[MAX_PAYLOAD_SIZE];
			int r = recv_packet(client_fd, &type, buffer, &length);
			if (r > 0 && type == PKT_FILE_META) {
				handle_file_receive(client_fd, (struct file_metadata *)buffer);
			}
		} else if (argc <= 1) {
			printf("No file received from client.\n");
		}

		close(client_fd);
		close(server_fd);
	} else {
		printf("No clients found\n");
	}

	return 0;
}
