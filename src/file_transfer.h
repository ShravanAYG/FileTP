#ifndef FILE_TRANSFER_H
#define FILE_TRANSFER_H

#include <stdint.h>

struct file_metadata {
	uint64_t file_size;
	char filename[256];
};

void get_unused_filename(const char *orig_name, char *out_name);
int send_file(int sock_fd, const char *filepath);
int handle_file_receive(int sock_fd, struct file_metadata *meta);

#endif
