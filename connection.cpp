#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <utility>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "connection.h"

using namespace std;

// The socket calls below are written ::like_this on purpose. 'using namespace std' also
// brings in std::bind, which can hijack a plain bind(...) call and fail to compile.

#ifdef MSG_NOSIGNAL
static const int SEND_FLAGS = MSG_NOSIGNAL;   // Linux: a send to a closed peer fails instead of killing us
#else
static const int SEND_FLAGS = 0;              // macOS: we ignore SIGPIPE below instead
#endif

static void ignoreSigpipe() {
    signal(SIGPIPE, SIG_IGN);
}

Connection::Connection() : sockFd(-1) {
}

Connection::Connection(int fd) : sockFd(fd) {
}

Connection::~Connection() {
    close();
}

Connection::Connection(Connection &&other) noexcept : sockFd(other.sockFd), inbox(std::move(other.inbox)) {
    other.sockFd = -1;
}

Connection &Connection::operator=(Connection &&other) noexcept {
    if(this != &other) {
        close();
        sockFd = other.sockFd;
        inbox = std::move(other.inbox);
        other.sockFd = -1;
    }
    return *this;
}

void Connection::close() {
    if(sockFd >= 0) {
        ::close(sockFd);
        sockFd = -1;
    }
    inbox.clear();
}

bool Connection::isOpen() const {
    return sockFd >= 0;
}

int Connection::fd() const {
    return sockFd;
}

// ---- setting up a connection ----

Connection Connection::listenAndAccept(int port, string *peerIp) {
    ignoreSigpipe();

    int listenFd = ::socket(AF_INET, SOCK_STREAM, 0);
    if(listenFd < 0) {
        perror("socket");
        return Connection();
    }

    // lets us restart the program right away without "Address already in use"
    int yes = 1;
    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));   // host byte order -> network byte order

    if(::bind(listenFd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
        perror("bind");
        ::close(listenFd);
        return Connection();
    }
    if(::listen(listenFd, 1) < 0) {
        perror("listen");
        ::close(listenFd);
        return Connection();
    }

    // accept() hands back a NEW socket just for this client; the listening socket is done after that
    sockaddr_in peer;
    socklen_t peerLen = sizeof(peer);
    int fd;
    do {
        fd = ::accept(listenFd, reinterpret_cast<sockaddr *>(&peer), &peerLen);
    } while(fd < 0 && errno == EINTR);
    ::close(listenFd);

    if(fd < 0) {
        perror("accept");
        return Connection();
    }

    if(peerIp != nullptr) {
        char text[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &peer.sin_addr, text, sizeof(text));
        *peerIp = text;
    }
    return Connection(fd);
}

Connection Connection::connectTo(const string &host, int port) {
    ignoreSigpipe();

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *found = nullptr;
    int rc = getaddrinfo(host.c_str(), to_string(port).c_str(), &hints, &found);
    if(rc != 0) {
        cerr << "Could not look up " << host << ": " << gai_strerror(rc) << "\n";
        return Connection();
    }

    int fd = -1;
    int lastError = 0;
    for(struct addrinfo *p = found; p != nullptr; p = p->ai_next) {
        fd = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if(fd < 0) {
            lastError = errno;
            continue;
        }
        if(::connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
        lastError = errno;
        ::close(fd);
        fd = -1;
    }
    freeaddrinfo(found);

    if(fd < 0) {
        errno = lastError;
        perror("connect");
        return Connection();
    }
    return Connection(fd);
}

// ---- sending ----

// send() may take fewer bytes than we offered, so keep going until everything is out
bool Connection::sendAll(const char *data, size_t len) {
    if(sockFd < 0) return false;

    while(len > 0) {
        ssize_t n = ::send(sockFd, data, len, SEND_FLAGS);
        if(n < 0) {
            if(errno == EINTR) continue;
            return false;
        }
        data += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

bool Connection::sendLine(const string &line) {
    string data = line + "\n";
    return sendAll(data.data(), data.size());
}

// ---- receiving ----
// TCP is a stream of bytes, not a stream of messages: one recv() can return half a line or
// three lines. So bytes pile up in 'inbox' and lines are cut out of it.

RecvStatus Connection::readAvailable() {
    char chunk[1024];
    while(true) {
        ssize_t n = ::recv(sockFd, chunk, sizeof(chunk), 0);
        if(n > 0) {
            inbox.append(chunk, static_cast<size_t>(n));
            return RECV_OK;
        }
        if(n == 0) return RECV_CLOSED;       // the other side closed the connection
        if(errno == EINTR) continue;
        return RECV_ERROR;
    }
}

LineStatus Connection::nextLine(string &line) {
    while(true) {
        size_t end = inbox.find('\n');

        if(end == string::npos) {
            // no '\n' yet; if the buffer is already full-length one can never fit
            if(inbox.size() >= MAX_LINE) return LINE_TOO_LONG;
            return LINE_NONE;
        }
        if(end + 1 > MAX_LINE) return LINE_TOO_LONG;

        line = inbox.substr(0, end);
        inbox.erase(0, end + 1);
        if(!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);   // telnet sends \r\n
        if(line.empty()) continue;           // blank lines are ignored
        return LINE_READY;
    }
}

RecvStatus Connection::recvLine(string &line, int timeoutMs) {
    while(true) {
        LineStatus status = nextLine(line);
        if(status == LINE_READY) return RECV_OK;
        if(status == LINE_TOO_LONG) return RECV_TOO_LONG;

        struct pollfd waiting;
        waiting.fd = sockFd;
        waiting.events = POLLIN;
        waiting.revents = 0;
        int ready = ::poll(&waiting, 1, timeoutMs);
        if(ready < 0) {
            if(errno == EINTR) continue;
            return RECV_ERROR;
        }
        if(ready == 0) return RECV_TIMEOUT;

        RecvStatus got = readAvailable();
        if(got != RECV_OK) return got;
    }
}