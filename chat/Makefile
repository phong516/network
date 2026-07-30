CC = gcc
CFLAGS = -Wall -O2
LIBS = -lws2_32

all: server.exe client.exe

server.exe: server.c chat_common.h
	$(CC) $(CFLAGS) server.c -o server.exe $(LIBS)

client.exe: client.c chat_common.h
	$(CC) $(CFLAGS) client.c -o client.exe $(LIBS)

clean:
	-del /Q *.exe 2>nul

.PHONY: all clean
