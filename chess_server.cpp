// Host side of the networked chess game: waits for ONE opponent, does the handshake, then plays.
// Build: make chess_server
// Run:   ./chess_server <port> [white|black]
//        ./chess_server 5000 white
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include "chess.h"
#include "connection.h"
#include "netgame.h"
#include "protocol.h"

using namespace std;

static void usage(const char *program) {
    cerr << "usage: " << program << " <port> [white|black]\n"
         << "  port         the port to listen on (the guest connects to this)\n"
         << "  white|black  the color YOU play (default: white)\n";
}

// Prints this computer's IPv4 addresses, so the host knows what to give the guest.
static void showMyAddresses(int port) {
    struct ifaddrs *list = nullptr;
    if(getifaddrs(&list) != 0) return;

    cout << "Tell your opponent to run one of these:\n";
    bool any = false;
    for(struct ifaddrs *p = list; p != nullptr; p = p->ifa_next) {
        if(p->ifa_addr == nullptr || p->ifa_addr->sa_family != AF_INET) continue;
        if(!(p->ifa_flags & IFF_UP) || (p->ifa_flags & IFF_LOOPBACK)) continue;
        char text[INET_ADDRSTRLEN];
        const sockaddr_in *addr = reinterpret_cast<const sockaddr_in *>(p->ifa_addr);
        inet_ntop(AF_INET, &addr->sin_addr, text, sizeof(text));
        cout << "  ./chess_client " << text << " " << port << "    (" << p->ifa_name << ")\n";
        any = true;
    }
    freeifaddrs(list);
    if(!any) cout << "  (no network address found)\n";
    cout << "Same machine: ./chess_client 127.0.0.1 " << port << "\n"
         << "Same Wi-Fi or LAN: use the address above. Over the internet: use your public IP\n"
         << "with port " << port << " forwarded to this computer (see CHESS_PROTOCOL.md 15.2).\n";
}

int main(int argc, char **argv) {
    if(argc < 2 || argc > 3) {
        usage(argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    if(port < 1 || port > 65535) {
        cerr << "Port must be between 1 and 65535.\n";
        return 1;
    }

    int hostColor = 0;
    if(argc == 3) {
        string color = argv[2];
        if(color == "white") hostColor = 0;
        else if(color == "black") hostColor = 1;
        else {
            usage(argv[0]);
            return 1;
        }
    }

    showMyAddresses(port);
    cout << "\nWaiting for an opponent on port " << port << "...\n" << flush;
    string peerIp;
    Connection conn = Connection::listenAndAccept(port, &peerIp);
    if(!conn.isOpen()) return 1;
    cout << "Connection from " << peerIp << ". Waiting for HELLO...\n";

    // ---- handshake: the first line must be  HELLO <version> ----
    string line;
    RecvStatus got = conn.recvLine(line, HANDSHAKE_TIMEOUT_MS);
    if(got == RECV_TIMEOUT) {
        cerr << "The opponent connected but never said HELLO.\n";
        return 1;
    }
    if(got == RECV_TOO_LONG) {
        conn.sendLine(errorLine(ERR_TOO_LONG, "line too long"));
        cerr << "The opponent sent a line that was too long.\n";
        return 1;
    }
    if(got != RECV_OK) {
        cerr << "The opponent disconnected before the handshake finished.\n";
        return 1;
    }

    Message hello;
    if(!parseMessage(line, hello)) {
        conn.sendLine(errorLine(ERR_MALFORMED, "could not parse that line"));
        return 1;
    }
    if(hello.verb != "HELLO") {
        conn.sendLine(errorLine(ERR_WRONG_STATE, "expected HELLO"));
        return 1;
    }
    if(hello.params.size() != 1 || hello.hasTrailing) {
        conn.sendLine(errorLine(ERR_MALFORMED, "usage: HELLO <version>"));
        return 1;
    }
    if(hello.params[0] != to_string(PROTOCOL_VERSION)) {
        conn.sendLine(errorLine(ERR_VERSION, "supported: " + to_string(PROTOCOL_VERSION)));
        cerr << "The opponent speaks protocol version " << hello.params[0] << ", not " << PROTOCOL_VERSION << ".\n";
        return 1;
    }

    // WELCOME <your-color>   (the color is the GUEST's color)
    int guestColor = 1 - hostColor;
    conn.sendLine("WELCOME " + ChessBoard::colorName(guestColor));

    NetGame game(conn, hostColor);
    game.run();
    return 0;
}