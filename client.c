#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>

#define MAGIC_REQUEST "NETDISCOVER_REQ"
#define MAGIC_REPLY   "NETDISCOVER_REPLY"

#define UDP_PORT 50506

struct server_info {
	int port;
	struct in_addr ip;
	int success;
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

	memset(&broadcast, 0, sizeof(broadcast));
	broadcast.sin_family = AF_INET;
	broadcast.sin_port = htons(UDP_PORT);
	broadcast.sin_addr.s_addr = INADDR_BROADCAST;

	sendto(sock, MAGIC_REQUEST, strlen(MAGIC_REQUEST), 0, (struct sockaddr *)&broadcast, sizeof(broadcast));

	int n = recvfrom(sock,
			 buffer,
			 sizeof(buffer) - 1,
			 0,
			 (struct sockaddr *)&server,
			 &len);

	buffer[n] = '\0';

	if (strcmp(buffer, MAGIC_REPLY "|50505") == 0) {

		res->port = 50505;
		res->ip = server.sin_addr;
		res->success = 1;
	}

	close(sock);
	return NULL;
}

int main(void)
{
	pthread_t tid;

	struct server_info res = { 0 };

	pthread_create(&tid, NULL, discover_server, &res);

	int count = 0;

	while (res.success != 1 && count < 20) {
		printf("Searching for server...\n");
		sleep(1);
		count++;
	}

	if (res.success)
		printf("Server found: %s:%d\n", inet_ntoa(res.ip), res.port);
	else
		printf("Server not found\n");

	pthread_join(tid, NULL);

	return 0;
}
