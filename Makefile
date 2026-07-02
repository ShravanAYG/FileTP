CC = gcc
CFLAGS = -Wall -Wextra -Werror -O2
LDFLAGS = -lpthread

SRCDIR = src
BUILDDIR = build

LIB_SRCS = $(SRCDIR)/net_utils.c $(SRCDIR)/file_transfer.c $(SRCDIR)/client_lib.c $(SRCDIR)/server_lib.c
LIB_OBJS = $(BUILDDIR)/net_utils.o $(BUILDDIR)/file_transfer.o $(BUILDDIR)/client_lib.o $(BUILDDIR)/server_lib.o
LIB = $(BUILDDIR)/libfiletransfer.a

all: fltp_server fltp_client

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/%.o: $(SRCDIR)/%.c | $(BUILDDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB): $(LIB_OBJS)
	ar rcs $@ $^

fltp_server: $(BUILDDIR)/server.o $(LIB)
	$(CC) $(CFLAGS) $< -L$(BUILDDIR) -lfiletransfer $(LDFLAGS) -o $@

fltp_client: $(BUILDDIR)/client.o $(LIB)
	$(CC) $(CFLAGS) $< -L$(BUILDDIR) -lfiletransfer $(LDFLAGS) -o $@

clean:
	rm -rf $(BUILDDIR) fltp_server fltp_client

install: all
	install -d /usr/local/bin
	install -m 755 fltp_server /usr/local/bin/
	install -m 755 fltp_client /usr/local/bin/
	install -d /usr/local/share/applications
	install -m 644 fltp_server.desktop /usr/local/share/applications/

.PHONY: all clean install
