CXX      = g++
CXXFLAGS = -g -Wall -Wextra -std=c++11
SHELL    = bash
OBJDIR   = objects

NET = $(OBJDIR)/connection.o $(OBJDIR)/protocol.o $(OBJDIR)/netgame.o

all: main chess_server chess_client

# local game, two players at one keyboard
main: $(OBJDIR)/main.o $(OBJDIR)/chess.o
	$(CXX) $(CXXFLAGS) -o $@ $^

# networked game: one player runs the server, the other runs the client
chess_server: $(OBJDIR)/chess_server.o $(OBJDIR)/chess.o $(NET)
	$(CXX) $(CXXFLAGS) -o $@ $^

chess_client: $(OBJDIR)/chess_client.o $(OBJDIR)/chess.o $(NET)
	$(CXX) $(CXXFLAGS) -o $@ $^

# every .o goes into objects/ (the folder is created if it is missing)
$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

# which headers each file depends on
$(OBJDIR)/main.o $(OBJDIR)/chess.o: chess.h
$(OBJDIR)/connection.o: connection.h
$(OBJDIR)/protocol.o: protocol.h
$(OBJDIR)/netgame.o $(OBJDIR)/chess_server.o $(OBJDIR)/chess_client.o: chess.h connection.h protocol.h netgame.h

run: main
	./main

clean:
	rm -rf $(OBJDIR) main chess_server chess_client

.PHONY: all run clean