#include "Game.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

GameData G;
Move history[ROWS * COLS * 4];
int historyCount = 0;
Move redoStack[ROWS * COLS * 4];
int redoCount = 0;

int replayActive = 0;
int replayPos = 0;
Board replayBoard;

const int TURN_TIME_MS = 15000;

void ClearBoard(Board b) {
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) b[r][c] = 0;
}

void StartMatch() {
    ClearBoard(G.board);
    G.state = STATE_PLAYING;
    G.winner = 0;
    G.movesDone = 0;
    G.totalMoves = 0;
    G.selectedCol = COLS / 2;
    G.mode = MODE_PVP;
    G.variant = VARIANT_STANDARD;
    G.roundNumber = 1;
    G.roundWins[0] = 0;
    G.roundWins[1] = 0;
    G.roundDraws = 0;
    G.starter = 1;
    G.player = 1;
    G.matchOver = 0;
    G.matchWinner = 0;
    G.timeLeftMs = TURN_TIME_MS;
    historyCount = 0;
    redoCount = 0;
    replayActive = 0;
}

void ResetRound() {
    ClearBoard(G.board);
    G.state = STATE_PLAYING;
    G.winner = 0;
    G.movesDone = 0;
    G.totalMoves = 0;

    G.player = G.starter;
    G.selectedCol = COLS / 2;
    G.timeLeftMs = TURN_TIME_MS;
    historyCount = 0;
    redoCount = 0;
    replayActive = 0;
}

static void AdvanceAfterRound() {
    if (G.winner == 1) G.roundWins[0]++;
    else if (G.winner == 2) G.roundWins[1]++;
    else G.roundDraws++;

    if (G.roundWins[0] >= 2 || G.roundWins[1] >= 2 || G.roundNumber >= 3) {
        G.matchOver = 1;
        if (G.roundWins[0] > G.roundWins[1]) G.matchWinner = 1;
        else if (G.roundWins[1] > G.roundWins[0]) G.matchWinner = 2;
        else G.matchWinner = 0; 
        return;
    }
    G.roundNumber++;
    G.starter = (G.starter == 1) ? 2 : 1; 
    ResetRound();
}

void GameInit() { StartMatch(); }

int CanDrop(int col) {
    if (col < 0 || col >= COLS) return 0;
    if (G.state != STATE_PLAYING) return 0;
    if (replayActive) return 0;

    for (int r = 0; r < ROWS; r++)
        if (G.board[r][col] == 0) return 1;
    return 0; 
}

int CanPop(int col) {
    if (G.variant != VARIANT_POP_OUT) return 0;
    if (col < 0 || col >= COLS) return 0;
    if (G.state != STATE_PLAYING) return 0;
    if (replayActive) return 0;

    if (G.board[0][col] == 0) return 0;
    return (G.board[0][col] == G.player) ? 1 : 0;
}

int LandingRow(int col) {
    for (int r = 0; r < ROWS; r++)
        if (G.board[r][col] == 0) return r;
    return -1;
}

int DropPiece(int col) {
    if (!CanDrop(col)) return 0;
    G.selectedCol = col;
    return 1; 
}

void ApplyDropCompleted(int col) {
    int row = LandingRow(col);
    if (row < 0) return;

    Move mv;
    mv.type = MOVE_DROP;
    mv.col = col;
    mv.row = row;
    mv.who = G.player;
    mv.popped = 0;
    mv.prevWinner = G.winner;
    mv.prevMovesDone = G.movesDone;
    mv.prevPlayer = G.player;
    mv.prevSelCol = G.selectedCol;

    G.board[row][col] = G.player;
    G.movesDone++;
    G.totalMoves++;
    history[historyCount++] = mv;
    redoCount = 0; 
    G.timeLeftMs = TURN_TIME_MS; 

    if (CheckWinAt(row, col, G.player)) {
        G.winner = G.player;
        G.state = STATE_FINISHED;
    } else if (G.movesDone == ROWS * COLS) {
        G.winner = 0; 
        G.state = STATE_FINISHED;
    } else {
        G.player = (G.player == 1) ? 2 : 1;

        if (!CanDrop(G.selectedCol)) {
            for (int c = 0; c < COLS; c++)
                if (CanDrop(c)) { G.selectedCol = c; break; }
        }
    }
}

int PopOut(int col) {
    if (!CanPop(col)) return 0;

    int who = G.player;
    int poppedDisc = G.board[0][col];

    Move mv;
    mv.type = MOVE_POP_OUT;
    mv.col = col;
    mv.row = -1;
    mv.who = who;
    mv.popped = poppedDisc;
    mv.prevWinner = G.winner;
    mv.prevMovesDone = G.movesDone;
    mv.prevPlayer = who;
    mv.prevSelCol = G.selectedCol;

    for (int r = 0; r < ROWS - 1; r++)
        G.board[r][col] = G.board[r + 1][col];
    G.board[ROWS - 1][col] = 0;
    G.movesDone--;
    G.totalMoves++;
    history[historyCount++] = mv;
    redoCount = 0;
    G.timeLeftMs = TURN_TIME_MS;

    int w = 0;
    for (int p = 1; p <= 2; p++) {
        int wr[4], wc[4];
        if (CheckWinFor(p, wr, wc)) { w = p; break; }
    }
    if (w != 0) {
        G.winner = w;
        G.state = STATE_FINISHED;
    } else {
        G.player = (who == 1) ? 2 : 1;
    }
    return 1;
}

void ApplyMoveCompleted(const Move& mv) {
    (void)mv; 
}

void Undo() {
    if (historyCount == 0 || replayActive) return;
    Move mv = history[--historyCount];
    if (mv.type == MOVE_DROP) {
        G.board[mv.row][mv.col] = 0;
        G.movesDone--;
    } else { 

        for (int r = ROWS - 1; r > 0; r--)
            G.board[r][mv.col] = G.board[r - 1][mv.col];
        G.board[0][mv.col] = mv.popped;
        G.movesDone++;
    }
    G.totalMoves--;
    G.player = mv.prevPlayer;
    G.selectedCol = mv.prevSelCol;
    G.winner = mv.prevWinner;
    G.state = (G.state == STATE_FINISHED && mv.prevWinner != 0)
                  ? STATE_FINISHED : STATE_PLAYING;
    G.timeLeftMs = TURN_TIME_MS;
    redoStack[redoCount++] = mv;
}

void Redo() {
    if (redoCount == 0 || replayActive) return;
    Move mv = redoStack[--redoCount];
    if (mv.type == MOVE_DROP) {
        G.board[mv.row][mv.col] = mv.who;
        G.movesDone++;
        if (CheckWinAt(mv.row, mv.col, mv.who)) {
            G.winner = mv.who;
            G.state = STATE_FINISHED;
        } else if (G.movesDone == ROWS * COLS) {
            G.winner = 0;
            G.state = STATE_FINISHED;
        }
    } else {
        int col = mv.col;
        for (int r = 0; r < ROWS - 1; r++)
            G.board[r][col] = G.board[r + 1][col];
        G.board[ROWS - 1][col] = 0;
        G.movesDone--;
        int w = 0;
        for (int p = 1; p <= 2; p++) {
            int wr[4], wc[4];
            if (CheckWinFor(p, wr, wc)) { w = p; break; }
        }
        if (w != 0) { G.winner = w; G.state = STATE_FINISHED; }
    }
    G.player = mv.who;
    G.totalMoves++;
    history[historyCount++] = mv;
    G.timeLeftMs = TURN_TIME_MS;
}

static int CheckDirection(int row, int col, int who, int dr, int dc,
                          int outR[4], int outC[4]) {
    int lineR[12], lineC[12], count = 0, nNeg = 0, nr[4], nc[4];
    for (int step = 1; step <= 3; step++) {
        int r = row - dr * step, c = col - dc * step;
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS || G.board[r][c] != who) break;
        nr[nNeg] = r; nc[nNeg] = c; nNeg++;
    }
    for (int i = nNeg - 1; i >= 0; i--) { lineR[count] = nr[i]; lineC[count] = nc[i]; count++; }
    int pivot = count;
    lineR[count] = row; lineC[count] = col; count++;
    for (int step = 1; step <= 3; step++) {
        int r = row + dr * step, c = col + dc * step;
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS || G.board[r][c] != who) break;
        lineR[count] = r; lineC[count] = c; count++;
    }
    if (count < 4) return 0;
    int start = pivot - 3;
    if (start < 0) start = 0;
    if (start > count - 4) start = count - 4;
    for (int i = 0; i < 4; i++) { outR[i] = lineR[start + i]; outC[i] = lineC[start + i]; }
    return 1;
}

int CheckWinAt(int row, int col, int who) {
    static int dummyR[4], dummyC[4];
    return CheckDirection(row, col, who, 0, 1, dummyR, dummyC) ||
           CheckDirection(row, col, who, 1, 0, dummyR, dummyC) ||
           CheckDirection(row, col, who, 1, 1, dummyR, dummyC) ||
           CheckDirection(row, col, who, 1, -1, dummyR, dummyC);
}

int CheckWinFor(int who, int outR[4], int outC[4]) {
    static const int dirs[4][2] = {{0,1},{1,0},{1,1},{1,-1}};
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            if (G.board[r][c] != who) continue;
            for (int d = 0; d < 4; d++) {
                int er = r + dirs[d][0] * 3, ec = c + dirs[d][1] * 3;
                if (er < 0 || er >= ROWS || ec < 0 || ec >= COLS) continue;
                bool ok = true;
                int rr[4], cc[4];
                for (int i = 0; i < 4; i++) {
                    rr[i] = r + dirs[d][0] * i;
                    cc[i] = c + dirs[d][1] * i;
                    if (G.board[rr[i]][cc[i]] != who) { ok = false; break; }
                }
                if (ok) {
                    for (int i = 0; i < 4; i++) { outR[i] = rr[i]; outC[i] = cc[i]; }
                    return 1;
                }
            }
        }
    return 0;
}

int CheckWinFull(int outR[4], int outC[4]) {
    int wr[4], wc[4];
    if (CheckWinFor(1, wr, wc)) {
        for (int i = 0; i < 4; i++) { outR[i] = wr[i]; outC[i] = wc[i]; }
        return 1;
    }
    if (CheckWinFor(2, wr, wc)) {
        for (int i = 0; i < 4; i++) { outR[i] = wr[i]; outC[i] = wc[i]; }
        return 1;
    }
    return 0;
}

void BuildReplayBoard(int pos) {
    ClearBoard(replayBoard);
    for (int i = 0; i < pos && i < historyCount; i++) {
        const Move& mv = history[i];
        if (mv.type == MOVE_DROP) {
            replayBoard[mv.row][mv.col] = mv.who;
        } else {
            int col = mv.col;
            for (int r = 0; r < ROWS - 1; r++)
                replayBoard[r][col] = replayBoard[r + 1][col];
            replayBoard[ROWS - 1][col] = 0;
        }
    }
    replayPos = pos;
}

void EnterReplay() {
    if (replayActive) return;
    replayActive = 1;
    BuildReplayBoard(historyCount);
}

void ExitReplay() {
    replayActive = 0;
}

void ReplayStep(int dir) {
    if (!replayActive) return;
    int np = replayPos + dir;
    if (np < 0) np = 0;
    if (np > historyCount) np = historyCount;
    BuildReplayBoard(np);
}

int SaveGame(const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "CONNECT4SAVE v1\n");
    fprintf(f, "%d %d %d %d %d %d %d %d %d\n",
            G.state, G.player, G.winner, G.movesDone, G.totalMoves,
            G.mode, G.variant, G.roundNumber, G.starter);
    fprintf(f, "%d %d %d %d %d %d %d\n",
            G.roundWins[0], G.roundWins[1], G.roundDraws,
            G.matchOver, G.matchWinner, G.selectedCol, G.timeLeftMs);
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) fprintf(f, "%d%c", G.board[r][c], c == COLS - 1 ? '\n' : ' ');
    }
    fprintf(f, "%d\n", historyCount);
    for (int i = 0; i < historyCount; i++) {
        const Move& mv = history[i];
        fprintf(f, "%d %d %d %d %d %d %d %d %d\n",
                mv.type, mv.col, mv.row, mv.who, mv.popped,
                mv.prevWinner, mv.prevMovesDone, mv.prevPlayer, mv.prevSelCol);
    }
    fclose(f);
    return 1;
}

static int ScanInts(const char* s, int* out, int n) {
    for (int i = 0; i < n; i++) {
        while (*s == ' ' || *s == '\t') s++;
        if (*s < '0' || *s > '9') { if (*s != '-') return 0; }
        char* end = nullptr;
        long v = strtol(s, &end, 10);
        if (end == s) return 0;
        out[i] = (int)v;
        s = end;
    }
    return 1;
}

int LoadGame(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;

    GameData tmp;
    int nums[9];
    char line[128];

    if (!fgets(line, sizeof(line), f) || strncmp(line, "CONNECT4SAVE", 11) != 0) {
        fclose(f); return 0;
    }
    if (!fgets(line, sizeof(line), f) || !ScanInts(line, nums, 9)) { fclose(f); return 0; }
    tmp.state = nums[0]; tmp.player = nums[1]; tmp.winner = nums[2];
    tmp.movesDone = nums[3]; tmp.totalMoves = nums[4];
    tmp.mode = nums[5]; tmp.variant = nums[6];
    tmp.roundNumber = nums[7]; tmp.starter = nums[8];

    if (!fgets(line, sizeof(line), f) || !ScanInts(line, nums, 7)) { fclose(f); return 0; }
    tmp.roundWins[0] = nums[0]; tmp.roundWins[1] = nums[1]; tmp.roundDraws = nums[2];
    tmp.matchOver = nums[3]; tmp.matchWinner = nums[4];
    tmp.selectedCol = nums[5]; tmp.timeLeftMs = nums[6];

    int cells[COLS];
    for (int r = 0; r < ROWS; r++) {
        if (!fgets(line, sizeof(line), f) || !ScanInts(line, cells, COLS)) { fclose(f); return 0; }
        for (int c = 0; c < COLS; c++) {
            if (cells[c] < 0 || cells[c] > 2) { fclose(f); return 0; }
            tmp.board[r][c] = cells[c];
        }
    }

    if (!fgets(line, sizeof(line), f)) { fclose(f); return 0; }
    int hcount = atoi(line);
    if (hcount < 0 || hcount > ROWS * COLS * 4) { fclose(f); return 0; }
    for (int i = 0; i < hcount; i++) {
        if (!fgets(line, sizeof(line), f) || !ScanInts(line, nums, 9)) { fclose(f); return 0; }
        Move& mv = history[i];
        mv.type = (MoveType)nums[0]; mv.col = nums[1]; mv.row = nums[2];
        mv.who = nums[3]; mv.popped = nums[4];
        mv.prevWinner = nums[5]; mv.prevMovesDone = nums[6];
        mv.prevPlayer = nums[7]; mv.prevSelCol = nums[8];
        if (mv.col < 0 || mv.col >= COLS || mv.who < 1 || mv.who > 2) { fclose(f); return 0; }
    }
    fclose(f);

    G = tmp;
    historyCount = hcount;
    redoCount = 0;
    replayActive = 0;
    return 1;
}

void ContinueAfterRound() {
    if (G.matchOver || G.state != STATE_FINISHED) return;
    AdvanceAfterRound();
}

void TickTimer(int ms) {
    if (G.state != STATE_PLAYING || replayActive) return;
    G.timeLeftMs -= ms;
    if (G.timeLeftMs <= 0) {
        G.timeLeftMs = 0;

        G.winner = (G.player == 1) ? 2 : 1;
        G.state = STATE_FINISHED;
    }
}
