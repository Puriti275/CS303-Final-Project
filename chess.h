#pragma once

#include <string>
#include <iostream>
#include <vector>

using namespace std;

class ChessBoard {
    public:

        ChessBoard();
        void display();
        void play();                // two players at one keyboard

        // Cells point into 'pieces', so a copy of the board would point into the ORIGINAL's
        // pieces. Copying is switched off; work on the board in place instead.
        ChessBoard(const ChessBoard &) = delete;
        ChessBoard &operator=(const ChessBoard &) = delete;

        // ---- used by the network layer (netgame.cpp); nothing here knows about sockets ----
        int sideToMove() const;                                   // 0 = white, 1 = black
        static string colorName(int color);                       // "white" or "black"
        static bool parseSquare(const string &square, int &row, int &col);   // "e2" -> row 6, col 4
        static bool parseMove(const string &move, int &fromRow, int &fromCol, int &toRow, int &toCol);  // "e2e4"

        // The one place the rules live. isLegalMove only checks; tryMove checks, moves the
        // piece and passes the turn. 'error' explains a refusal in words.
        bool isLegalMove(int fromRow, int fromCol, int toRow, int toCol, int color, string &error) const;
        bool tryMove(int fromRow, int fromCol, int toRow, int toCol, int color, string &error);

    private:

        struct Piece {
            //int value; // King = 10, Queen = 8, Rook = 5, Bishop & Knight = 3, Pawn = 1
            int color; // 1 for black, 0 for white
            char type; // 'K'=King, 'Q'=Queen, 'R'=Rook, 'B'=Bishop, 'N'=Knight, 'P'=Pawn
        };

        struct Cell {
            int row;
            int col;
            Piece* pieceOccupied;
        };

        vector<vector<Cell> > board;
        vector<Piece> pieces;
        int currentTurn;                 // color that moves next: 0 = white (moves first), 1 = black
        void checkBoard();
        int stringToMove(string &move);
        bool pieceCanReach(const Cell &from, int row, int col) const;   // the shape rules for each piece
        void applyMove(Cell &from, int row, int col);                   // moves the piece, no checks
        void welcome();
};
