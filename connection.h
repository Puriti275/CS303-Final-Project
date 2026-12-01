#pragma once

#include <cstddef>
#include <string>

using namespace std;

// Longest line allowed on the wire, counting the '\n' (CHESS_PROTOCOL.md, section 4).
const size_t MAX_LINE = 256;

enum RecvStatus { RECV_OK, RECV_CLOSED, RECV_ERROR, RECV_TIMEOUT, RECV_TOO_LONG };
enum LineStatus { LINE_READY, LINE_NONE, LINE_TOO_LONG };

// Owns one TCP socket and turns its byte stream into lines.
// It knows nothing about chess: it only moves text lines back and forth.
class Connection {
    public:

        Connection();                        // starts closed
        explicit Connection(int fd);         // takes ownership of an open socket
        ~Connection();                       // closes the socket

        Connection(const Connection &) = delete;              // two owners of one fd would close it twice
        Connection &operator=(const Connection &) = delete;
        Connection(Connection &&other) noexcept;              // moving hands the socket over
        Connection &operator=(Connection &&other) noexcept;

        // Host: listen on a port, wait for ONE client, then stop listening.
        // Guest: connect to a host ('host' may be an IP address or a hostname).
        // On failure they print why and return a closed Connection (isOpen() is false).
        static Connection listenAndAccept(int port, string *peerIp = nullptr);
        static Connection connectTo(const string &host, int port);

        bool sendLine(const string &line);   // sends line + '\n', looping over partial sends

        // Blocking read of one full line (without its '\n'). timeoutMs < 0 waits forever.
        RecvStatus recvLine(string &line, int timeoutMs);

        // The two halves of recvLine, for event loops that poll() the socket themselves:
        RecvStatus readAvailable();          // one recv(), added to the buffer
        LineStatus nextLine(string &line);   // pulls one complete line out of the buffer (no I/O)

        bool isOpen() const;
        int fd() const;                      // for poll()
        void close();

    private:

        int sockFd;
        string inbox;                        // bytes received that are not a complete line yet
        bool sendAll(const char *data, size_t len);
};