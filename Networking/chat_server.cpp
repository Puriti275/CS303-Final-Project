// Minimal TCP chat server: waits for ONE client, then chats.
// Build: g++ -std=c++17 -Wall -o chat_server chat_server.cpp
// Run:   ./chat_server 5000
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include "chat_common.h"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " <port>\n";
        return 1;
    }
    int port = std::atoi(argv[1]);

    // 1. Create a TCP socket (a file descriptor).
    int listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) { perror("socket"); return 1; }

    // Let us restart the server immediately without "Address already in use".
    int yes = 1;
    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    // 2. Bind it to a port on all local interfaces.
    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons(static_cast<uint16_t>(port));  // host -> network byte order
    if (bind(listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("bind");
        return 1;
    }

    // 3. Mark it as a listening socket.
    if (listen(listenFd, 1) < 0) { perror("listen"); return 1; }
    std::cout << "Waiting for a client on port " << port << "...\n";

    // 4. Block until a client connects. accept() returns a NEW socket
    //    dedicated to that client; listenFd keeps its listening role.
    sockaddr_in clientAddr{};
    socklen_t clientLen = sizeof(clientAddr);
    int connFd = accept(listenFd, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
    if (connFd < 0) { perror("accept"); return 1; }

    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip));
    std::cout << "Client connected from " << ip << "\n";

    close(listenFd);  // we only want one client, so stop listening

    chatLoop(connFd);

    close(connFd);
    return 0;
}