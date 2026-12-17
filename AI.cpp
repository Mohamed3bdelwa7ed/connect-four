#include "AI.h"
#include <cstdlib>
#include <ctime>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>

AIStats gAIStats;
AIResult gAIResult;
int gAIPending = 0;

static int gLevel = AI_DEEP;
static std::mutex gResultMutex;        
static std::atomic<bool> gSearchAbort{false};

const int MAX_DEPTH = 8;               
const int TIME_BUDGET_MS = 2000;       
const int WIN_SCORE = 1000000;         

unsigned long long ZOBRIST[ROWS][COLS][3];
unsigned long long ZOBRIST_SIDE;
unsigned long long ZOBRIST_VARIANT[2];
static bool zobristReady = false;

void InitZobrist() {
    srand((unsigned)time(nullptr) ^ 0x5EEDu);
    auto rnd = []() -> unsigned long long {
        unsigned long long a = ((unsigned long long)rand() << 32) | (unsigned)rand();
        unsigned long long b = ((unsigned long long)rand() << 32) | (unsigned)rand();
        return a ^ (b * 0x9E3779B97F4A7C15ULL);
    };
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            for (int p = 1; p <= 2; p++)
                ZOBRIST[r][c][p] = rnd();
    ZOBRIST_SIDE = rnd();
    ZOBRIST_VARIANT[0] = rnd(); 
    ZOBRIST_VARIANT[1] = rnd(); 
    zobristReady = true;
}

unsigned long long BoardHash(const Board b, int side, int variant) {
    unsigned long long h = ZOBRIST_VARIANT[variant & 1];
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (b[r][c]) h ^= ZOBRIST[r][c][b[r][c]];
    if (side == 2) h ^= ZOBRIST_SIDE;
    return h;
}

enum TTBound { TT_EXACT = 0, TT_LOWER = 1, TT_UPPER = 2 };

struct TTEntry {
    unsigned long long key;   
    int depth;
    int score;
    int bound;                
    int bestMove;
};

const int TT_SIZE = 1 << 18; 
TTEntry gTT[TT_SIZE];

void TTGet(unsigned long long key, TTEntry& out) {
    const TTEntry& e = gTT[key % TT_SIZE];
    if (e.key != 0 && e.key == key) out = e;
    else out.key = 0;
}

void TTStore(unsigned long long key, int depth, int score, int bound, int bestMove) {
    TTEntry& e = gTT[key % TT_SIZE];
    e.key = key;
    e.depth = depth;
    e.score = score;
    e.bound = bound;
    e.bestMove = bestMove;
}

int Evaluate(const Board b, int me) {
    const int opp = (me == 1) ? 2 : 1;
    int score = 0;
    static const int dirs[4][2] = {{0,1},{1,0},{1,1},{1,-1}};
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            for (int d = 0; d < 4; d++) {
                int er = r + dirs[d][0] * 3, ec = c + dirs[d][1] * 3;
                if (er < 0 || er >= ROWS || ec < 0 || ec >= COLS) continue;
                int own = 0, empty = 0;
                bool dead = false;
                for (int i = 0; i < 4; i++) {
                    int v = b[r + dirs[d][0]*i][c + dirs[d][1]*i];
                    if (v == me) own++;
                    else if (v == opp) { dead = true; break; }
                    else empty++;
                }
                if (dead) continue;
                if (own == 4) score += WIN_SCORE / 10;
                else if (own == 3 && empty == 1) score += 10;
                else if (own == 2 && empty == 2) score += 2;
            }
        }
    }

    for (int r = 0; r < ROWS; r++) {
        if (b[r][3] == me) score += 3;
        else if (b[r][3] == opp) score -= 3;
    }
    return score;
}

static bool HasWinAt(const Board b, int row, int col) {
    const int who = b[row][col];
    if (!who) return false;
    static const int dirs[4][2] = {{0,1},{1,0},{1,1},{1,-1}};
    for (int d = 0; d < 4; d++) {
        int count = 1;
        for (int s = 1; s <= 3; s++) {
            int r = row + dirs[d][0]*s, c = col + dirs[d][1]*s;
            if (r < 0 || r >= ROWS || c < 0 || c >= COLS || b[r][c] != who) break;
            count++;
        }
        for (int s = 1; s <= 3; s++) {
            int r = row - dirs[d][0]*s, c = col - dirs[d][1]*s;
            if (r < 0 || r >= ROWS || c < 0 || c >= COLS || b[r][c] != who) break;
            count++;
        }
        if (count >= 4) return true;
    }
    return false;
}

static bool BoardFull(const Board b) {
    for (int c = 0; c < COLS; c++)
        if (b[ROWS - 1][c] == 0) return false;
    return true;
}

const int ORDER[COLS] = {3, 2, 4, 1, 5, 0, 6};

static long long gNodes = 0;
static std::atomic<int> gElapsedMs{0};
static std::chrono::steady_clock::time_point gSearchStart;
static std::atomic<bool> gTimeUp{false};

static bool SearchOver() {
    return gSearchAbort.load() || gTimeUp.load();
}

int SearchNode(Board b, int depth, int alpha, int beta, int me, int side,
               int& bestOut) {
    gNodes++;
    if (SearchOver()) return 0;

    static int publishCounter = 0;
    if ((++publishCounter & 1023) == 0) {
        gElapsedMs.store((int)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - gSearchStart).count());
        if (gElapsedMs.load() > TIME_BUDGET_MS) gTimeUp.store(true);
    }
    if (SearchOver()) return 0;

    unsigned long long key = BoardHash(b, side, G.variant);
    TTEntry tt;
    TTGet(key, tt);
    int ttMove = -1;
    if (tt.key != 0) {
        ttMove = tt.bestMove;
        if (tt.depth >= depth) {
            if (tt.bound == TT_EXACT) return tt.score;
            if (tt.bound == TT_LOWER && tt.score > alpha) alpha = tt.score;
            else if (tt.bound == TT_UPPER && tt.score < beta) beta = tt.score;
            if (alpha >= beta) return tt.score;
        }
    }

    if (depth == 0 || BoardFull(b)) {
        int s = Evaluate(b, me);
        TTStore(key, depth, s, TT_EXACT, -1);
        bestOut = -1;
        return s;
    }

    const bool maximizing = (side == me);
    int bestScore = maximizing ? -WIN_SCORE * 2 : WIN_SCORE * 2;
    int localBest = -1;

    int tried[COLS] = {0};
    for (int pass = 0; pass < 2 && !SearchOver(); pass++) {
        for (int i = 0; i < COLS; i++) {
            int col = (pass == 0 && ttMove >= 0 && !tried[ttMove]) ? ttMove : ORDER[i];
            if (tried[col]) continue;
            tried[col] = 1;

            int row = -1;
            for (int r = 0; r < ROWS; r++) if (b[r][col] == 0) { row = r; break; }
            if (row < 0) continue; 

            b[row][col] = side;
            int val;
            if (HasWinAt(b, row, col)) {
                val = maximizing ? (WIN_SCORE + depth * 100)
                                 : -(WIN_SCORE + depth * 100);
            } else {
                int childBest = -1;
                val = SearchNode(b, depth - 1, alpha, beta, me,
                                 (side == 1) ? 2 : 1, childBest);
                if (childBest >= 0 && localBest < 0) localBest = col;

                if (maximizing && val > bestScore) localBest = col;
                else if (!maximizing && val < bestScore) localBest = col;
            }
            b[row][col] = 0;

            if (maximizing) {
                if (val > bestScore) { bestScore = val; localBest = col; }
                if (val > alpha) alpha = val;
            } else {
                if (val < bestScore) { bestScore = val; localBest = col; }
                if (val < beta) beta = val;
            }
            if (alpha >= beta) break; 
        }
    }

    if (localBest < 0) localBest = 3; 

    int bound = (bestScore <= alpha) ? TT_UPPER
              : (bestScore >= beta) ? TT_LOWER : TT_EXACT;
    TTStore(key, depth, bestScore, bound, localBest);
    bestOut = localBest;
    return bestScore;
}

void DeepSearchRun(const Board start, int me, int variant,
                   int& outCol, int& outDepth, long long& outNodes, int& outScore) {
    gNodes = 0;
    gSearchAbort.store(false);
    gTimeUp.store(false);
    gElapsedMs.store(0);
    gSearchStart = std::chrono::steady_clock::now();

    int bestCol = -1, bestScore = 0, reached = 0;

    for (int depth = 1; depth <= MAX_DEPTH; depth++) {
        Board b;
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++) b[r][c] = start[r][c];

        int col = -1;
        int score = SearchNode(b, depth, -WIN_SCORE * 2, WIN_SCORE * 2,
                               me, me, col);
        if (SearchOver() && depth > 1) break; 

        bestCol = (col >= 0) ? col : bestCol;
        bestScore = score;
        reached = depth;

        gAIStats.depthReached = depth;
        gAIStats.nodes = gNodes;
        gAIStats.score = score;

        if (gElapsedMs.load() > TIME_BUDGET_MS) break; 
        if (score >= WIN_SCORE) break;                 
        if (BoardFull(start)) break;
    }

    outCol = bestCol;
    outDepth = reached;
    outNodes = gNodes;
    outScore = bestScore;
}

static int FindImmediateWin(Board b, int who) {
    for (int i = 0; i < COLS; i++) {
        int col = ORDER[i]; 
        int row = -1;
        for (int r = 0; r < ROWS; r++) if (b[r][col] == 0) { row = r; break; }
        if (row < 0) continue;
        b[row][col] = who;
        bool wins = HasWinAt(b, row, col);
        b[row][col] = 0;
        if (wins) return col;
    }
    return -1;
}

static int RulesMove(Board b, int me) {
    int win = FindImmediateWin(b, me);
    if (win >= 0) return win;                       
    int opp = (me == 1) ? 2 : 1;
    int block = FindImmediateWin(b, opp);
    if (block >= 0) return block;                  
    for (int i = 0; i < COLS; i++)
        if (b[ROWS - 1][ORDER[i]] == 0) return ORDER[i];
    return -1;
}

void AIInit(int level) {
    gLevel = level;
    if (!zobristReady) InitZobrist();
    gAIStats.level = level;
    gAIStats.active = 0;
    gAIStats.depthReached = 0;
    gAIStats.nodes = 0;
    gAIStats.score = 0;
    gAIStats.ttHits = 0;
    gAIPending = 0;
    gSearchAbort.store(false);
    gTimeUp.store(false);
    gAIResult.done = 0;
    gAIResult.col = -1;
    gAIResult.abort = 0;
}

static int RandomColumn(const Board b) {
    int options[COLS], n = 0;
    for (int c = 0; c < COLS; c++)
        if (b[ROWS - 1][c] == 0) options[n++] = c;
    return n ? options[rand() % n] : -1;
}

void AIRequestMove() {
    if (gAIPending) return;
    gAIPending = 1;
    gAIStats.active = 1;
    gSearchAbort.store(false);
    gTimeUp.store(false);

    {
        std::lock_guard<std::mutex> lock(gResultMutex);
        gAIResult.done = 0;
        gAIResult.col = -1;
    }

    Board b;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) b[r][c] = G.board[r][c];
    const int me = G.player;

    if (gLevel == AI_RANDOM) {
        int col = RandomColumn(b);
        std::lock_guard<std::mutex> lock(gResultMutex);
        gAIResult.col = col;
        gAIResult.done = 1;
        gAIStats.active = 0;
        return;
    }

    if (gLevel == AI_RULES) {
        int col = RulesMove(b, me);
        std::lock_guard<std::mutex> lock(gResultMutex);
        gAIResult.col = col;
        gAIResult.done = 1;
        gAIStats.active = 0;
        return;
    }

    const int variant = G.variant;
    std::thread([b, me, variant]() {
        int col = -1, depth = 0, score = 0;
        long long nodes = 0;
        DeepSearchRun(b, me, variant, col, depth, nodes, score);
        std::lock_guard<std::mutex> lock(gResultMutex);
        gAIResult.col = col;
        gAIResult.depth = depth;
        gAIResult.nodes = nodes;
        gAIResult.score = score;
        gAIResult.abort = gSearchAbort.load() ? 1 : 0;
        gAIResult.done = 1;
    }).detach();
}

int AICanAct() {
    return gAIPending;
}

// Cancel any in-flight search (used when leaving the game for the
// setup screen). The background thread finishes on its own; its result
// is marked aborted so a late arrival is ignored.
void AICancelSearch() {
    gSearchAbort.store(true);
    gTimeUp.store(true);
    std::lock_guard<std::mutex> lock(gResultMutex);
    gAIResult.done = 0;
    gAIResult.col = -1;
    gAIPending = 0;
    gAIStats.active = 0;
}

void AIUpdate() {
    if (!gAIPending) return;
    int col = -1;
    int aborted = 0;
    bool done = false;
    {
        std::lock_guard<std::mutex> lock(gResultMutex);
        if (gAIResult.done) {
            col = gAIResult.col;
            aborted = gAIResult.abort;
            gAIResult.done = 0; 
            done = true;
            gAIPending = 0;
            gAIStats.active = 0;
        }
    }
    if (done && !aborted && col >= 0 && CanDrop(col)) {
        gAILastMove = col;
        gAIHasMove = 1;
    }
}

int gAILastMove = -1;
int gAIHasMove = 0;

void HintCompute(int labels[COLS]) {
    if (!zobristReady) InitZobrist();
    for (int c = 0; c < COLS; c++) labels[c] = HINT_NONE;

    const int me = G.player;
    const int opp = (me == 1) ? 2 : 1;
    Board b;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) b[r][c] = G.board[r][c];

    gNodes = 0;
    gSearchAbort.store(false);
    gTimeUp.store(false);
    gSearchStart = std::chrono::steady_clock::now();

    for (int col = 0; col < COLS; col++) {
        int row = -1;
        for (int r = 0; r < ROWS; r++) if (b[r][col] == 0) { row = r; break; }
        if (row < 0) continue; 

        b[row][col] = me;
        if (HasWinAt(b, row, col)) {
            labels[col] = HINT_WIN; 
            b[row][col] = 0;
            continue;
        }

        int worst = WIN_SCORE * 2;
        for (int oc = 0; oc < COLS; oc++) {
            int orow = -1;
            for (int r = 0; r < ROWS; r++) if (b[r][oc] == 0) { orow = r; break; }
            if (orow < 0) continue; 
            b[orow][oc] = opp;
            int val;
            if (HasWinAt(b, orow, oc)) {
                val = -(WIN_SCORE + 100); 
            } else {
                int dummy = -1;
                val = SearchNode(b, 4, -WIN_SCORE * 2, WIN_SCORE * 2,
                                 me, me, dummy);
            }
            b[orow][oc] = 0;
            if (val < worst) worst = val;
        }
        b[row][col] = 0;

        if (worst <= -WIN_SCORE / 2) labels[col] = HINT_LOSE;      
        else if (worst >= WIN_SCORE / 2) labels[col] = HINT_WIN;   
        else labels[col] = HINT_UNCLEAR;
    }
}
