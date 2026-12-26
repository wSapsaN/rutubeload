#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <cstring>
#include <chrono>
#include <iostream>
#include <netdb.h>

int tcp_ping(const char* host, int port, int timeout_ms);