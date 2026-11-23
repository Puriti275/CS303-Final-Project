// Minimal TCP chat client: connects to the server, then chats.
// Build: g++ -std=c++17 -Wall -o chat_client chat_client.cpp
// Run:   ./chat_client 127.0.0.1 5000
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include "chat_common.h"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: " << argv[0] << " <server-ip> <port>\n";
        return 1;
    }
    int port = std::atoi(argv[2]);

    // 1. Create a TCP socket.
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return 1; }

    // 2. Describe the server's address.
    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port   = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, argv[1], &server.sin_addr) != 1) {  // text IP -> binary
        std::cerr << "invalid IP address: " << argv[1] << "\n";
        return 1;
    }

    // 3. Connect (performs the TCP handshake).
    if (connect(fd, reinterpret_cast<sockaddr*>(&server), sizeof(server)) < 0) {
        perror("connect");
        return 1;
    }

    chatLoop(fd);

    close(fd);
    return 0;
}