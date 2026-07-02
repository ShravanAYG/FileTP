#include <jni.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <poll.h>
#include <android/log.h>

#include "client_lib.h"
#include "file_transfer.h"
#include "net_utils.h"

#define LOG_TAG "FileTP-JNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// Global state for discovery
static struct server_info g_server = { 0 };
static int g_discovered = 0;

JNIEXPORT jstring JNICALL
Java_com_filetp_client_MainActivity_discoverServer(JNIEnv *env, jobject thiz)
{
	(void)thiz;
	memset(&g_server, 0, sizeof(g_server));
	g_discovered = 0;

	pthread_t tid;
	pthread_create(&tid, NULL, discover_server, &g_server);

	// Wait up to 20 seconds for discovery
	int count = 0;
	while (g_server.success != 1 && count < 200) {
		usleep(100000); // 100ms
		count++;
	}

	pthread_join(tid, NULL);

	if (g_server.success) {
		g_discovered = 1;
		char result[64];
		snprintf(result, sizeof(result), "%s:%d", inet_ntoa(g_server.ip), g_server.port);
		LOGI("Server discovered: %s", result);
		return (*env)->NewStringUTF(env, result);
	}

	LOGE("Server not found");
	return NULL;
}

JNIEXPORT jstring JNICALL
Java_com_filetp_client_MainActivity_sendFile(JNIEnv *env, jobject thiz, jstring filePath)
{
	(void)thiz;
	if (!g_discovered) {
		return (*env)->NewStringUTF(env, "Error: No server discovered");
	}

	const char *path = (*env)->GetStringUTFChars(env, filePath, NULL);
	if (!path) {
		return (*env)->NewStringUTF(env, "Error: Invalid file path");
	}

	int sock_fd = client_connect(g_server.ip, g_server.port);
	if (sock_fd < 0) {
		(*env)->ReleaseStringUTFChars(env, filePath, path);
		return (*env)->NewStringUTF(env, "Error: Connection failed");
	}

	LOGI("Connected, sending file: %s", path);
	int ret = send_file(sock_fd, path);
	(*env)->ReleaseStringUTFChars(env, filePath, path);

	// Also check if server is sending a file back
	struct pollfd pfd = { .fd = sock_fd, .events = POLLIN };
	int pr = poll(&pfd, 1, 2000);
	if (pr > 0 && (pfd.revents & POLLIN)) {
		uint32_t type;
		uint32_t length;
		char buffer[MAX_PAYLOAD_SIZE];
		int r = recv_packet(sock_fd, &type, buffer, &length);
		if (r > 0 && type == PKT_FILE_META) {
			handle_file_receive(sock_fd, (struct file_metadata *)buffer);
		}
	}

	close(sock_fd);

	if (ret == 0) {
		return (*env)->NewStringUTF(env, "File sent successfully!");
	} else {
		return (*env)->NewStringUTF(env, "Error: File send failed");
	}
}

JNIEXPORT jstring JNICALL
Java_com_filetp_client_MainActivity_receiveFile(JNIEnv *env, jobject thiz, jstring saveDir)
{
	(void)thiz;
	if (!g_discovered) {
		return (*env)->NewStringUTF(env, "Error: No server discovered");
	}

	const char *dir = (*env)->GetStringUTFChars(env, saveDir, NULL);
	if (!dir) {
		return (*env)->NewStringUTF(env, "Error: Invalid save directory");
	}

	// Change to save directory so files are saved there
	char old_cwd[512];
	if (getcwd(old_cwd, sizeof(old_cwd)) == NULL) {
		old_cwd[0] = '\0';
	}
	chdir(dir);
	(*env)->ReleaseStringUTFChars(env, saveDir, dir);

	int sock_fd = client_connect(g_server.ip, g_server.port);
	if (sock_fd < 0) {
		if (old_cwd[0]) chdir(old_cwd);
		return (*env)->NewStringUTF(env, "Error: Connection failed");
	}

	LOGI("Connected, waiting for file...");

	// Wait for incoming file
	struct pollfd pfd = { .fd = sock_fd, .events = POLLIN };
	int pr = poll(&pfd, 1, 10000); // Wait up to 10s
	if (pr > 0 && (pfd.revents & POLLIN)) {
		uint32_t type;
		uint32_t length;
		char buffer[MAX_PAYLOAD_SIZE];
		int r = recv_packet(sock_fd, &type, buffer, &length);
		if (r > 0 && type == PKT_FILE_META) {
			struct file_metadata *meta = (struct file_metadata *)buffer;
			handle_file_receive(sock_fd, meta);
			close(sock_fd);
			if (old_cwd[0]) chdir(old_cwd);

			char msg[512];
			snprintf(msg, sizeof(msg), "File received: %s", meta->filename);
			return (*env)->NewStringUTF(env, msg);
		}
	}

	close(sock_fd);
	if (old_cwd[0]) chdir(old_cwd);
	return (*env)->NewStringUTF(env, "Error: No file received from server");
}
