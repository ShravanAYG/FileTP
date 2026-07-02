#include "file_transfer.h"
#include "net_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void get_unused_filename(const char *orig_name, char *out_name)
{
	struct stat st;
	if (stat(orig_name, &st) != 0) {
		strcpy(out_name, orig_name);
		return;
	}

	char base[240];
	char ext[240];
	strncpy(base, orig_name, sizeof(base) - 1);
	base[sizeof(base) - 1] = '\0';
	ext[0] = '\0';

	char *dot = strrchr(base, '.');
	if (dot && dot != base) {
		strncpy(ext, dot, sizeof(ext) - 1);
		ext[sizeof(ext) - 1] = '\0';
		*dot = '\0';
	}

	int counter = 1;
	while (1) {
		snprintf(out_name, 512, "%s_%d%s", base, counter, ext);
		if (stat(out_name, &st) != 0) {
			break;
		}
		counter++;
	}
}

int send_file(int sock_fd, const char *filepath)
{
	FILE *f = fopen(filepath, "rb");
	if (!f) {
		perror("fopen");
		return -1;
	}

	fseek(f, 0, SEEK_END);
	uint64_t size = ftell(f);
	fseek(f, 0, SEEK_SET);

	const char *filename = strrchr(filepath, '/');
	if (filename) filename++;
	else filename = filepath;

	struct file_metadata meta;
	meta.file_size = size;
	strncpy(meta.filename, filename, sizeof(meta.filename) - 1);
	meta.filename[sizeof(meta.filename) - 1] = '\0';

	printf("Sending file metadata: %s (%lu bytes)...\n", meta.filename, (unsigned long)meta.file_size);
	if (send_packet(sock_fd, PKT_FILE_META, &meta, sizeof(meta)) < 0) {
		fclose(f);
		return -1;
	}

	char buffer[MAX_PAYLOAD_SIZE];
	size_t read_bytes;
	while ((read_bytes = fread(buffer, 1, sizeof(buffer), f)) > 0) {
		if (send_packet(sock_fd, PKT_FILE_DATA, buffer, read_bytes) < 0) {
			fclose(f);
			return -1;
		}
	}

	printf("File data sent. Sending EOF...\n");
	if (send_packet(sock_fd, PKT_FILE_EOF, NULL, 0) < 0) {
		fclose(f);
		return -1;
	}

	fclose(f);
	printf("File sent successfully!\n");
	return 0;
}

int handle_file_receive(int sock_fd, struct file_metadata *meta)
{
	char out_name[512];
	get_unused_filename(meta->filename, out_name);
	printf("\nReceiving file %s, saving as %s...\n", meta->filename, out_name);

	FILE *f = fopen(out_name, "wb");
	if (!f) {
		perror("fopen output file");
		return -1;
	}

	uint32_t type;
	uint32_t length;
	char buffer[MAX_PAYLOAD_SIZE];
	uint64_t total_received = 0;

	while (1) {
		int r = recv_packet(sock_fd, &type, buffer, &length);
		if (r <= 0) {
			printf("Connection lost while receiving file.\n");
			fclose(f);
			return -1;
		}

		if (type == PKT_FILE_DATA) {
			if (length > 0) {
				fwrite(buffer, 1, length, f);
				total_received += length;
			}
		} else if (type == PKT_FILE_EOF) {
			break;
		} else {
			printf("Unexpected packet type %u during file transfer.\n", type);
			fclose(f);
			return -1;
		}
	}

	fclose(f);
	printf("File received successfully! Saved as %s (%lu bytes)\n", out_name, (unsigned long)total_received);
	return 0;
}
