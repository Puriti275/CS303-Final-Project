// Shared helpers for the tiny TCP chat demo.
// stuff
#pragma once

#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <csignal>
#include <cerrno>
#include <cstdio>
#include <iostream>

// send() may transfer fewer bytes than requested, so loop until all are sent.
inline bool sendAll(int fd, const char *data, size_t len)
{
    while (len > 0)
    {
        ssize_t n = send(fd, data, len, 0);
        if (n < 0)
        {
            if (errno == EINTR)
                continue; // interrupted by a signal: retry
            perror("send");
            return false;
        }
        data += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

// Full-duplex chat: watch the keyboard AND the socket at the same time.
// poll() sleeps until at least one of them has data ready.
inline void chatLoop(int fd)
{
    // Writing to a socket the peer already closed raises SIGPIPE, which would
    // kill the program. Ignore it so send() just returns an error instead.
    std::signal(SIGPIPE, SIG_IGN);

    pollfd fds[2];
    fds[0] = {STDIN_FILENO, POLLIN, 0}; // keyboard
    fds[1] = {fd, POLLIN, 0};           // network

    char buf[1024];
    std::cout << "Connected. Type a message and press Enter. Ctrl-D to quit.\n";

    while (true)
    {
        if (poll(fds, 2, -1) < 0)
        {
            if (errno == EINTR)
                continue;
            perror("poll");
            break;
        }

        // Something typed locally -> send it to the peer.
        // POLLHUP is included because a closed pipe on stdin reports POLLHUP
        // (not POLLIN); read() then returns 0 and we exit instead of spinning.
        if (fds[0].revents & (POLLIN | POLLHUP))
        {
            ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
            if (n <= 0)
                break; // EOF (Ctrl-D) or error
            if (!sendAll(fd, buf, static_cast<size_t>(n)))
                break;
        }

        // Something arrived from the peer -> print it.
        if (fds[1].revents & (POLLIN | POLLHUP))
        {
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n == 0)
            {
                std::cout << "[peer disconnected]\n";
                break;
            }
            if (n < 0)
            {
                if (errno == EINTR)
                    continue;
                perror("recv");
                break;
            }
            std::cout << "them: ";
            std::cout.write(buf, n);
            std::cout.flush();
        }
    }
}