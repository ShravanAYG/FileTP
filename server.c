#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>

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

int main(void)
{
	pthread_t tid;
	struct client_info res = { 0 };
	pthread_create(&tid, NULL, udp_discovery_responder, &res);

	/* Do other work here while discovery waits */

	int count = 0;
	while (res.success != 1 && count < 200) {
		printf("Searching for a client..\n");
		usleep(2000000);
		count++;
	}
	if (res.success)
		printf("Client found: %s:%d\n", inet_ntoa(res.ip), res.port);
	else
		printf("No clients found\n");

	pthread_join(tid, NULL);

	return 0;
}
