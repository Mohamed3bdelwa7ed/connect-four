#include "Graphics.h"
#include "Game.h"
#include "AI.h"
#include <gl/gl.h>
#include <gl/glu.h>
#include <gl/glut.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <chrono>

int winWidth = W, winHeight = H;
int use3D = 0;
float camAngle = 0.0f;
int paused = 0;
float pulse = 0.0f;
char statusMsg[80] = "";
int statusTimer = 0;
int hintLabels[COLS];
int hintActive = 0;

int animating = 0;
int animRow = -1, animCol = -1, animPlayer = 0;
float animY = 0.0f, animVel = 0.0f;
int bounceCount = 0;
static int animApplied = 0;

int popAnimating = 0;
int popCol = -1;
float popShift = 0.0f;

int gameStarted = 0;
int setupMode = MODE_PVP;
int setupVariant = VARIANT_STANDARD;

const float PANEL_X = 830.0f;

const float START_BTN_L = 380.0f, START_BTN_B = 240.0f;
const float START_BTN_R = 620.0f, START_BTN_T = 300.0f;

// Compact "Back to Setup" button, top-right of the gameplay screen.
const float BACK_BTN_L = 868.0f, BACK_BTN_B = 756.0f;
const float BACK_BTN_R = 986.0f, BACK_BTN_T = 788.0f;
static int backBtnHover = 0;

static int BackBtnHitAt(float x, float y) {
    return (x >= BACK_BTN_L && x <= BACK_BTN_R &&
            y >= BACK_BTN_B && y <= BACK_BTN_T) ? 1 : 0;
}

static int BackBtnHitTest(int mx, int my) {
    float x, y;
    WindowToWorld(mx, my, x, y);
    return BackBtnHitAt(x, y);
}

enum SetupItem { SETUP_NONE = -1, SETUP_PVP = 0, SETUP_PVC = 1,
                 SETUP_AI1 = 2, SETUP_AI2 = 3, SETUP_AI3 = 4,
                 SETUP_STD = 5, SETUP_POP = 6, SETUP_START = 7 };

static int setupHover = SETUP_NONE;

static int SetupHitAt(float x, float y) {
    if (x >= START_BTN_L && x <= START_BTN_R &&
        y >= START_BTN_B && y <= START_BTN_T)
        return SETUP_START;
    if (x < 340 || x > 660) return SETUP_NONE;

    const bool pvp = (setupMode == MODE_PVP);
    const float varY = pvp ? 540.0f : 380.0f;

    if (y >= 605 && y <= 629) return SETUP_PVP;
    if (y >= 573 && y <= 597) return SETUP_PVC;
    if (!pvp) {
        if (y >= 505 && y <= 529) return SETUP_AI1;
        if (y >= 473 && y <= 497) return SETUP_AI2;
        if (y >= 441 && y <= 465) return SETUP_AI3;
    }
    if (y >= varY - 7 && y <= varY + 17) return SETUP_STD;
    if (y >= varY - 39 && y <= varY - 15) return SETUP_POP;
    return SETUP_NONE;
}

static int SetupHitTest(int mx, int my) {
    float x, y;
    if (use3D) {
        x = winWidth > 0 ? (float)mx * W / winWidth : (float)mx;
        y = winHeight > 0 ? (float)(winHeight - my) * H / winHeight
                          : (float)(H - my);
    } else {
        WindowToWorld(mx, my, x, y);
    }
    return SetupHitAt(x, y);
}

float viewScale = 1.0f, viewOffX = 0.0f, viewOffY = 0.0f;

const float CAM_DIST = 14.0f;
const float CAM_HEIGHT = 5.0f;

void SetStatus(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(statusMsg, sizeof(statusMsg), fmt, ap);
    va_end(ap);
    statusTimer = 180; 
}

void SetStatusSafe(const char* msg) {
    strncpy(statusMsg, msg, sizeof(statusMsg) - 1);
    statusMsg[sizeof(statusMsg) - 1] = '\0';
    statusTimer = 180;
}

void WindowToWorld(int mx, int my, float& wx, float& wy) {
    wx = (mx - viewOffX) / viewScale;
    wy = (winHeight - my - viewOffY) / viewScale;
}

int ColumnAtWorld(float wx) {
    if (wx < LEFT || wx >= RIGHT) return -1;
    return (int)((wx - LEFT) / CELL);
}

void Rect(float l, float b, float r, float t) {
    glBegin(GL_QUADS);
    glVertex2f(l, b); glVertex2f(r, b); glVertex2f(r, t); glVertex2f(l, t);
    glEnd();
}

void Circle(float x, float y, float radius) {
    glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y);
    for (int i = 0; i <= 48; i++) {
        float a = 6.2831853f * i / 48.0f;
        glVertex2f(x + cosf(a) * radius, y + sinf(a) * radius);
    }
    glEnd();
}

void CircleOutline(float x, float y, float radius) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 48; i++) {
        float a = 6.2831853f * i / 48.0f;
        glVertex2f(x + cosf(a) * radius, y + sinf(a) * radius);
    }
    glEnd();
}

void Text(float x, float y, const char* s, void* font) {
    glRasterPos2f(x, y);
    for (int i = 0; s[i]; i++) glutBitmapCharacter(font, s[i]);
}

void CenterText(float x, float y, const char* s, void* font) {
    int width = 0;
    for (int i = 0; s[i]; i++) width += glutBitmapWidth(font, s[i]);
    Text(x - width / 2.0f, y, s, font);
}

void Token(float x, float y, int who) {
    glColor3f(0.025f, 0.055f, 0.12f); Circle(x + 2, y - 3, RADIUS + 1);
    if (who == 1) glColor3f(0.93f, 0.16f, 0.19f);
    else glColor3f(1.0f, 0.78f, 0.12f);
    Circle(x, y, RADIUS);
    if (who == 1) glColor3f(1.0f, 0.48f, 0.48f);
    else glColor3f(1.0f, 0.91f, 0.48f);
    Circle(x - 10, y + 12, 6);
}

void Button(float l, float b, float r, float t, const char* label) {
    glColor3f(0.12f, 0.48f, 0.86f); Rect(l, b, r, t);
    glColor3f(0.65f, 0.82f, 1.0f); glLineWidth(2);
    glBegin(GL_LINE_LOOP);
    glVertex2f(l, b); glVertex2f(r, b); glVertex2f(r, t); glVertex2f(l, t);
    glEnd(); glLineWidth(1);
    glColor3f(1, 1, 1);
    CenterText((l + r) / 2, (b + t) / 2 - 6, label, GLUT_BITMAP_HELVETICA_18);
}

int winR[4] = {-1,-1,-1,-1}, winC[4] = {-1,-1,-1,-1};

void DrawBackButton() {
    if (!gameStarted) return;
    if (backBtnHover) {
        glColor3f(0.16f, 0.55f, 0.92f);
        Rect(BACK_BTN_L, BACK_BTN_B, BACK_BTN_R, BACK_BTN_T);
    } else {
        glColor3f(0.12f, 0.40f, 0.72f);
        Rect(BACK_BTN_L, BACK_BTN_B, BACK_BTN_R, BACK_BTN_T);
    }
    glColor3f(0.65f, 0.82f, 1.0f);
    glLineWidth(1);
    glBegin(GL_LINE_LOOP);
    glVertex2f(BACK_BTN_L, BACK_BTN_B); glVertex2f(BACK_BTN_R, BACK_BTN_B);
    glVertex2f(BACK_BTN_R, BACK_BTN_T); glVertex2f(BACK_BTN_L, BACK_BTN_T);
    glEnd();
    glColor3f(1, 1, 1);
    CenterText((BACK_BTN_L + BACK_BTN_R) / 2, (BACK_BTN_B + BACK_BTN_T) / 2 - 5,
               "BACK TO SETUP", GLUT_BITMAP_HELVETICA_12);
}

// Return to the setup screen. All temporary gameplay state is reset:
// animations, replay, pause, hints, win-line blink data, pending AI
// actions and the turn timer.
void BackToSetup() {
    gAIHasMove = 0;
    AICancelSearch();
    AIInit(gAIStats.level ? gAIStats.level : AI_DEEP);
    animating = 0;
    animApplied = 0;
    popAnimating = 0;
    popCol = -1;
    popShift = 0.0f;
    replayActive = 0;
    paused = 0;
    hintActive = 0;
    pulse = 0.0f;
    for (int i = 0; i < 4; i++) winR[i] = winC[i] = -1;
    statusTimer = 0;
    gameStarted = 0;
    SetStatusSafe("Setup: choose mode, difficulty and variant");
}

void DrawHintLabels() {

    for (int c = 0; c < COLS; c++) {
        if (hintLabels[c] == HINT_NONE) continue;
        float x = LEFT + c * CELL + CELL / 2;
        if (hintLabels[c] == HINT_WIN) glColor3f(0.3f, 1.0f, 0.4f);
        else if (hintLabels[c] == HINT_LOSE) glColor3f(1.0f, 0.35f, 0.35f);
        else glColor3f(0.75f, 0.78f, 0.85f);
        const char* tag = (hintLabels[c] == HINT_WIN) ? "WIN"
                        : (hintLabels[c] == HINT_LOSE) ? "LOSE" : "?";
        CenterText(x, TOP + 52, tag, GLUT_BITMAP_HELVETICA_12);
    }
}

void DrawBoard2D() {
    const Board& b = replayActive ? replayBoard : G.board;

    glColor3f(0.10f, 0.29f, 0.65f); Rect(LEFT - 16, BOTTOM - 16, RIGHT + 16, TOP + 16);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
        float x = LEFT + c * CELL + CELL / 2, y = BOTTOM + r * CELL + CELL / 2;
        glColor3f(0.035f, 0.075f, 0.16f); Circle(x, y, RADIUS + 1);
        if (b[r][c]) Token(x, y, b[r][c]);
    }

    if (G.state == STATE_FINISHED && G.winner != 0 && !replayActive) {
        float blink = 0.55f + 0.45f * sinf(pulse * 3.0f);
        glLineWidth(4);
        glColor3f(blink, blink, blink);
        for (int i = 0; i < 4; i++) {
            if (winC[i] < 0) break;
            float x = LEFT + winC[i] * CELL + CELL / 2;
            float y = BOTTOM + winR[i] * CELL + CELL / 2;
            CircleOutline(x, y, RADIUS + 6);
        }
        glLineWidth(1);
    }

    if (animating) {
        Token(LEFT + animCol * CELL + CELL / 2, animY, animPlayer);
    } else if (G.state == STATE_PLAYING && !replayActive && !paused &&
               !popAnimating &&
               G.selectedCol >= 0 && G.selectedCol < COLS &&
               G.board[ROWS - 1][G.selectedCol] == 0) {

        float x = LEFT + G.selectedCol * CELL + CELL / 2;
        if (G.player == 1) glColor3f(0.93f, 0.16f, 0.19f);
        else glColor3f(1.0f, 0.78f, 0.12f);
        Circle(x, TOP + 23, RADIUS - 2);
    }

    if (hintActive && G.state == STATE_PLAYING && !replayActive) DrawHintLabels();
}

void DrawTurn() {
    if (replayActive) {
        glColor3f(0.6f, 0.8f, 1.0f);
        char buf[64];
        snprintf(buf, sizeof(buf), "REPLAY  move %d / %d   ( [ ] step, J exit )",
                 replayPos, historyCount);
        CenterText(500, 727, buf, GLUT_BITMAP_HELVETICA_18);
        return;
    }
    if (G.state != STATE_PLAYING) return;
    if (G.player == 1) glColor3f(1.0f, 0.48f, 0.48f);
    else glColor3f(1.0f, 0.86f, 0.35f);
    const char* who = (G.mode == MODE_PVC && G.player == 2) ? "COMPUTER"
                      : (G.player == 1) ? "RED PLAYER" : "YELLOW PLAYER";
    char buf[64];
    snprintf(buf, sizeof(buf), "%s'S TURN", who);
    CenterText(500, 727, buf, GLUT_BITMAP_HELVETICA_18);
}

static void FormatNodes(long long nodes, char* out, int size) {
    if (nodes >= 1000000)
        snprintf(out, size, "%.1fM", (double)nodes / 1000000.0);
    else if (nodes >= 1000)
        snprintf(out, size, "%.1fK", (double)nodes / 1000.0);
    else
        snprintf(out, size, "%lld", nodes);
}

static void DrawRadio(float cx, float cy, int on, int enabled) {
    if (enabled) glColor3f(0.58f, 0.76f, 0.96f);
    else glColor3f(0.25f, 0.29f, 0.35f);
    CircleOutline(cx, cy, 5.0f);
    if (on) {
        if (enabled) glColor3f(0.60f, 0.88f, 1.0f);
        else glColor3f(0.30f, 0.34f, 0.40f);
        Circle(cx, cy, 2.5f);
    }
}

static void SetupOption(float y, const char* label, int selected, int hovered) {
    if (hovered) {
        glColor3f(0.11f, 0.17f, 0.27f);
        Rect(340, y - 7, 660, y + 17);
    }
    if (selected) {
        glColor3f(0.09f, 0.16f, 0.30f);
        Rect(340, y - 7, 660, y + 17);
        glColor3f(0.25f, 0.45f, 0.75f);
        glLineWidth(2);
        glBegin(GL_LINE_LOOP);
        glVertex2f(340, y - 7); glVertex2f(660, y - 7);
        glVertex2f(660, y + 17); glVertex2f(340, y + 17);
        glEnd();
        glLineWidth(1);
    }
    DrawRadio(358, y + 5, selected, 1);
    if (selected) glColor3f(0.96f, 0.98f, 1.0f);
    else glColor3f(0.80f, 0.86f, 0.96f);
    Text(376, y, label, GLUT_BITMAP_HELVETICA_12);
}

void DrawSetupScreen() {
    const bool pvp = (setupMode == MODE_PVP);
    const float varY = pvp ? 540.0f : 380.0f;

    glColor3f(0.92f, 0.95f, 1.0f);
    CenterText(500, 690, "GAME SETUP", GLUT_BITMAP_TIMES_ROMAN_24);

    glColor3f(0.42f, 0.60f, 0.86f);
    Text(340, 640, "GAME MODE", GLUT_BITMAP_HELVETICA_12);
    SetupOption(612, "Player vs Player", pvp, setupHover == SETUP_PVP);
    SetupOption(580, "Player vs Computer", !pvp, setupHover == SETUP_PVC);

    if (!pvp) {
        glColor3f(0.42f, 0.60f, 0.86f);
        Text(340, 540, "AI DIFFICULTY", GLUT_BITMAP_HELVETICA_12);
        SetupOption(512, "Level 1: Random",
                    gAIStats.level == AI_RANDOM, setupHover == SETUP_AI1);
        SetupOption(480, "Level 2: Win / Block",
                    gAIStats.level == AI_RULES, setupHover == SETUP_AI2);
        SetupOption(448, "Level 3: Deep Search",
                    gAIStats.level == AI_DEEP, setupHover == SETUP_AI3);
    }

    glColor3f(0.42f, 0.60f, 0.86f);
    Text(340, varY + 28, "GAME VARIANT", GLUT_BITMAP_HELVETICA_12);
    SetupOption(varY, "Standard",
                setupVariant == VARIANT_STANDARD, setupHover == SETUP_STD);
    SetupOption(varY - 32, "Pop Out",
                setupVariant == VARIANT_POP_OUT, setupHover == SETUP_POP);

    Button(START_BTN_L, START_BTN_B, START_BTN_R, START_BTN_T, "START GAME");
}

static void StartGameFromSetup() {
    StartMatch();
    G.mode = setupMode;
    G.variant = setupVariant;
    AIInit(gAIStats.level ? gAIStats.level : AI_DEEP);
    gAIHasMove = 0;
    gameStarted = 1;
    SetStatusSafe(G.mode == MODE_PVC
                  ? "Player vs Computer - good luck!"
                  : "Player vs Player - good luck!");
}

static void ApplySetupSelection(int item) {
    switch (item) {
    case SETUP_PVP: setupMode = MODE_PVP; break;
    case SETUP_PVC: setupMode = MODE_PVC; break;
    case SETUP_AI1: AIInit(AI_RANDOM); break;
    case SETUP_AI2: AIInit(AI_RULES); break;
    case SETUP_AI3: AIInit(AI_DEEP); break;
    case SETUP_STD: setupVariant = VARIANT_STANDARD; break;
    case SETUP_POP: setupVariant = VARIANT_POP_OUT; break;
    case SETUP_START: StartGameFromSetup(); break;
    }
}

static void DrawInfoPanel() {
    float py = 700;
    char buf[96];

    glColor3f(0.58f, 0.66f, 0.78f);
    snprintf(buf, sizeof(buf), "Mode: %s",
             G.mode == MODE_PVP ? "PvP" : "CPU");
    Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 20;

    if (G.mode == MODE_PVC) {
        const char* lvl = (gAIStats.level == AI_RANDOM) ? "Easy"
                        : (gAIStats.level == AI_RULES) ? "Medium" : "Hard";
        snprintf(buf, sizeof(buf), "AI: %s", lvl);
        Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 20;
    }

    if (G.state == STATE_PLAYING && !replayActive && !paused) {
        int secs = (G.timeLeftMs + 999) / 1000;
        if (G.timeLeftMs <= 5000) glColor3f(1.0f, 0.40f, 0.40f);
        else glColor3f(0.92f, 0.95f, 1.0f);
        snprintf(buf, sizeof(buf), "Time: %ds", secs);
        Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12);
    } else {
        glColor3f(0.58f, 0.66f, 0.78f);
        Text(PANEL_X, py, paused ? "Paused" : "Time: -",
             GLUT_BITMAP_HELVETICA_12);
    }
    py -= 20;

    glColor3f(0.58f, 0.66f, 0.78f);
    snprintf(buf, sizeof(buf), "Match: %d-%d", G.roundWins[0], G.roundWins[1]);
    Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 20;
    snprintf(buf, sizeof(buf), "Round: %d/3", G.roundNumber);
    Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 24;

    if (G.mode == MODE_PVC && gAIStats.level == AI_DEEP) {
        char nodes[24];
        FormatNodes(gAIStats.nodes, nodes, sizeof(nodes));

        glColor3f(0.45f, 0.85f, 0.55f);
        snprintf(buf, sizeof(buf), "Depth: %d", gAIStats.depthReached);
        Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 16;
        snprintf(buf, sizeof(buf), "Nodes: %s", nodes);
        Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 16;
        snprintf(buf, sizeof(buf), "Eval: %+d", gAIStats.score);
        Text(PANEL_X, py, buf, GLUT_BITMAP_HELVETICA_12); py -= 20;

        float s = (float)gAIStats.score / 500.0f;
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        float frac = 0.5f + s * 0.5f;
        glColor3f(0.75f, 0.25f, 0.25f);
        Rect(PANEL_X, py, PANEL_X + 130, py + 9);
        glColor3f(0.25f, 0.85f, 0.4f);
        Rect(PANEL_X, py, PANEL_X + 130 * frac, py + 9);
        glColor3f(0.6f, 0.6f, 0.65f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(PANEL_X, py); glVertex2f(PANEL_X + 130, py);
        glVertex2f(PANEL_X + 130, py + 9); glVertex2f(PANEL_X, py + 9);
        glEnd();
    }
}

void DrawHelp() {

    glColor3f(0.42f, 0.48f, 0.58f);
    const char* lines[] = {
        "Arrows: select   Space/Down: drop   Mouse: hover+click",
        "H: hint   V: variant   O: pop out   P: pause   R: restart",
        "U: undo   Y: redo   J: replay   [ ]: step   S/L: save/load",
        "G: 2D/3D   A/D: camera   ESC: exit"
    };
    float y = 62;
    for (int i = 0; i < 4; i++) { Text(14, y, lines[i], GLUT_BITMAP_HELVETICA_12); y -= 14; }
}

void DrawStatus() {
    if (statusTimer <= 0) return;
    glColor3f(0.55f, 0.9f, 0.7f);
    CenterText(500, 22, statusMsg, GLUT_BITMAP_HELVETICA_12);
}

void DrawFinished() {
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.015f, 0.025f, 0.06f, 0.78f);
    Rect(LEFT - 16, BOTTOM - 16, RIGHT + 16, TOP + 16); glDisable(GL_BLEND);

    if (G.matchOver) {

        glColor3f(0.92f, 0.95f, 1.0f);
        char buf[80];
        snprintf(buf, sizeof(buf), "MATCH OVER  -  %d : %d", G.roundWins[0], G.roundWins[1]);
        CenterText(500, 500, buf, GLUT_BITMAP_TIMES_ROMAN_24);
        if (G.matchWinner == 1) glColor3f(1.0f, 0.48f, 0.48f);
        else if (G.matchWinner == 2) glColor3f(1.0f, 0.86f, 0.35f);
        else glColor3f(0.92f, 0.95f, 1.0f);
        const char* w = (G.matchWinner == 1) ? "RED PLAYER WINS THE MATCH!"
                      : (G.matchWinner == 2) ? "YELLOW PLAYER WINS THE MATCH!"
                      : "THE MATCH IS A DRAW!";
        CenterText(500, 460, w, GLUT_BITMAP_HELVETICA_18);
        glColor3f(0.58f, 0.66f, 0.78f);
        CenterText(500, 432, "Best score needed to win the match: 2 rounds",
                   GLUT_BITMAP_HELVETICA_12);
        glColor3f(0.88f, 0.91f, 0.97f);
        CenterText(500, 410, "Press SPACE or R for a new match.", GLUT_BITMAP_HELVETICA_12);
        return;
    }

    if (G.winner == 1) glColor3f(1.0f, 0.48f, 0.48f);
    else if (G.winner == 2) glColor3f(1.0f, 0.86f, 0.35f);
    else glColor3f(0.92f, 0.95f, 1.0f);
    if (G.winner == 1) CenterText(500, 440, "RED PLAYER WINS THE ROUND!", GLUT_BITMAP_TIMES_ROMAN_24);
    else if (G.winner == 2) CenterText(500, 440, "YELLOW PLAYER WINS THE ROUND!", GLUT_BITMAP_TIMES_ROMAN_24);
    else CenterText(500, 440, "IT'S A DRAW!", GLUT_BITMAP_TIMES_ROMAN_24);

    Button(380, 325, 620, 390, "NEXT ROUND");
    glColor3f(0.88f, 0.91f, 0.97f);
    CenterText(500, 285, "Press SPACE or click NEXT ROUND. R restarts the round.",
               GLUT_BITMAP_HELVETICA_12);
}

const float SPACING = 1.1f;
const float X0 = -(COLS - 1) * SPACING * 0.5f;
const float Y0 = -(ROWS - 1) * SPACING * 0.5f;

void BoardToWorld(int row, int col, float& x, float& y) {
    x = X0 + col * SPACING;
    y = Y0 + row * SPACING; 
}

void DrawBoard3D() {
    const Board& b = replayActive ? replayBoard : G.board;

    glClearColor(0.03f, 0.045f, 0.09f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    double aspect = winHeight > 0 ? (double)winWidth / winHeight : 1.25;
    gluPerspective(45.0, aspect, 1.0, 100.0);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    float ca = cosf(camAngle * 3.14159265f / 180.0f);
    float sa = sinf(camAngle * 3.14159265f / 180.0f);
    gluLookAt(CAM_DIST * ca, CAM_HEIGHT, CAM_DIST * sa,  
              0.0f, 0.0f, 0.0f,                          
              0.0f, 1.0f, 0.0f);                         

    glPushMatrix();
    glScalef(COLS * SPACING + 0.6f, ROWS * SPACING + 0.6f, 0.55f);
    glColor3f(0.10f, 0.29f, 0.70f);
    glutSolidCube(1.0f);
    glPopMatrix();

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            float x, y;
            BoardToWorld(r, c, x, y);
            glPushMatrix();
            glTranslatef(x, y, 0.30f);
            glColor3f(0.03f, 0.07f, 0.16f);
            glutSolidTorus(0.09f, 0.42f, 10, 24);
            glPopMatrix();

            if (b[r][c]) {
                glPushMatrix();
                glTranslatef(x, y, 0.32f);
                glScalef(1.0f, 1.0f, 0.35f); 
                if (b[r][c] == 1) glColor3f(0.93f, 0.16f, 0.19f);
                else glColor3f(1.0f, 0.78f, 0.12f);
                glutSolidSphere(0.42f, 18, 14);
                glPopMatrix();
            }
        }
    }

    if (G.state == STATE_FINISHED && G.winner != 0 && !replayActive) {
        float blink = 0.85f + 0.15f * sinf(pulse * 3.0f);
        for (int i = 0; i < 4; i++) {
            if (winC[i] < 0) break;
            float x, y;
            BoardToWorld(winR[i], winC[i], x, y);
            glPushMatrix();
            glTranslatef(x, y, 0.34f);
            glScalef(blink, blink, 0.1f);
            glColor3f(1, 1, 1);
            glutSolidTorus(0.03f, 0.46f, 8, 24);
            glPopMatrix();
        }
    }

    if (animating) {
        float x, yTarget;
        BoardToWorld(animRow, animCol, x, yTarget);
        float yTop = Y0 + (ROWS - 1) * SPACING + 1.2f;

        float frac = (animY - (BOTTOM + animRow * CELL + CELL / 2)) /
                     (TOP + 25 - (BOTTOM + animRow * CELL + CELL / 2));
        if (frac < 0) frac = 0;
        if (frac > 1) frac = 1;
        float y = yTarget + frac * (yTop - yTarget);
        glPushMatrix();
        glTranslatef(x, y, 0.32f);
        glScalef(1.0f, 1.0f, 0.35f);
        if (animPlayer == 1) glColor3f(0.93f, 0.16f, 0.19f);
        else glColor3f(1.0f, 0.78f, 0.12f);
        glutSolidSphere(0.42f, 18, 14);
        glPopMatrix();
    }

    if (G.state == STATE_PLAYING && !replayActive && !paused && !animating &&
        !popAnimating &&
        G.selectedCol >= 0 && G.selectedCol < COLS &&
        G.board[ROWS - 1][G.selectedCol] == 0) {
        float x = X0 + G.selectedCol * SPACING;
        float y = Y0 + (ROWS - 1) * SPACING + 1.0f;
        glPushMatrix();
        glTranslatef(x, y, 0.32f);
        glScalef(1.0f, 1.0f, 0.35f);
        if (G.player == 1) glColor3f(0.93f, 0.16f, 0.19f);
        else glColor3f(1.0f, 0.78f, 0.12f);
        glutSolidSphere(0.38f, 16, 12);
        glPopMatrix();
    }
}

void Draw3DOverlay() {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, W, 0, H);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    glColor3f(0.92f, 0.95f, 1.0f);
    CenterText(500, 770, "CONNECT FOUR  (3D)", GLUT_BITMAP_TIMES_ROMAN_24);
    if (gameStarted) {
        DrawTurn();
        DrawInfoPanel();
        DrawHelp();
        DrawBackButton();
    } else {
        DrawSetupScreen();
    }
    DrawStatus();
    if (gameStarted && G.state == STATE_FINISHED && !G.matchOver && !replayActive)
        DrawFinished();

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

void Display() {
    if (!use3D) {
        glClearColor(0.035f, 0.055f, 0.10f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION); glLoadIdentity();

        glOrtho(-viewOffX / viewScale, (winWidth - viewOffX) / viewScale,
                -viewOffY / viewScale, (winHeight - viewOffY) / viewScale, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();

        glColor3f(0.92f, 0.95f, 1.0f);
        CenterText(500, 770, "CONNECT FOUR", GLUT_BITMAP_TIMES_ROMAN_24);
        if (gameStarted) {
            DrawTurn();
            DrawBoard2D();
            DrawInfoPanel();
            DrawHelp();
            if (G.state == STATE_FINISHED && !replayActive) DrawFinished();
            DrawBackButton();
        } else {
            DrawSetupScreen();
        }
        DrawStatus();
    } else {
        glEnable(GL_DEPTH_TEST);
        DrawBoard3D();
        Draw3DOverlay();
    }
    glutSwapBuffers();
}

void StartDropAnim(int col) {
    if (animating || popAnimating) return;
    if (!CanDrop(col)) return;

    animRow = LandingRow(col);
    if (animRow < 0) return;
    animCol = col;
    animPlayer = G.player;
    animY = TOP + 25;
    animVel = 0.0f;
    bounceCount = 0;
    animApplied = 0;
    animating = 1;
}

void StartPopAnim(int col) {
    popCol = col;
    popShift = 0.0f;
    popAnimating = 1;
}

void RememberWinLine(int row, int col, int who) {
    if (!CheckWinAt(row, col, who)) {
        for (int i = 0; i < 4; i++) winR[i] = winC[i] = -1;
        return;
    }

    static const int dirs[4][2] = {{0,1},{1,0},{1,1},{1,-1}};
    for (int d = 0; d < 4; d++) {
        int cells[8][2], n = 0;
        cells[n][0] = row; cells[n][1] = col; n++;
        for (int s = 1; s <= 3; s++) {
            int r = row + dirs[d][0]*s, c = col + dirs[d][1]*s;
            if (r < 0 || r >= ROWS || c < 0 || c >= COLS || G.board[r][c] != who) break;
            cells[n][0] = r; cells[n][1] = c; n++;
        }
        for (int s = 1; s <= 3; s++) {
            int r = row - dirs[d][0]*s, c = col - dirs[d][1]*s;
            if (r < 0 || r >= ROWS || c < 0 || c >= COLS || G.board[r][c] != who) break;
            cells[n][0] = r; cells[n][1] = c; n++;
        }
        if (n >= 4) {

            int start = 0;
            for (int i = 0; i + 3 < n; i++) { start = i; break; }
            for (int i = 0; i < 4; i++) { winR[i] = cells[start+i][0]; winC[i] = cells[start+i][1]; }
            return;
        }
    }
}

void Timer(int value) {
    const int STEP_MS = 16;

    if (!paused && gameStarted) {

        if (animating) {
            float targetY = BOTTOM + animRow * CELL + CELL / 2;

            // Wall-clock delta. glutGet(GLUT_ELAPSED_TIME) only advances
            // while GLUT processes events, so a manually driven tick can
            // report the same value twice; std::chrono keeps the fall
            // smooth and correct in every case.
            static auto lastClock = std::chrono::steady_clock::now();
            auto nowClock = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(nowClock - lastClock).count();
            lastClock = nowClock;
            if (dt < 0.0005f) dt = 0.0005f;
            if (dt > 0.05f) dt = 0.05f;

            const float GRAVITY = 4687.5f;
            animVel += GRAVITY * dt;
            float nextY = animY - animVel * dt;

            if (nextY <= targetY) {
                if (bounceCount < 1 && animVel > 375.0f) {
                    // One small bounce, capped so the disc can never
                    // fly back above the hover line and re-trigger the
                    // fall on the next tick.
                    animY = targetY;
                    animVel = -animVel * 0.22f;
                    bounceCount++;
                    float cap = TOP + 20.0f;
                    float peak = targetY + (animVel * animVel) / (2.0f * GRAVITY);
                    if (peak > cap) {
                        float v = sqrtf(2.0f * GRAVITY * (cap - targetY));
                        animVel = v;
                    }
                } else {
                    animY = targetY;
                    animVel = 0.0f;
                    animating = 0;
                    if (!animApplied && LandingRow(animCol) == animRow) {
                        animApplied = 1;
                        ApplyDropCompleted(animCol);
                        if (G.state == STATE_FINISHED && G.winner != 0)
                            RememberWinLine(animRow, animCol, animPlayer);
                    }
                }
            } else {
                animY = nextY;
            }
        }

        if (popAnimating) {
            popShift += 0.12f;
            if (popShift >= 1.0f) {
                popShift = 0;
                popAnimating = 0;
                popCol = -1;
                if (G.state == STATE_FINISHED && G.winner != 0) {
                    int wr[4], wc[4];
                    if (CheckWinFull(wr, wc)) {
                        for (int i = 0; i < 4; i++) { winR[i] = wr[i]; winC[i] = wc[i]; }
                    }
                }
            }
        }

        if (G.state == STATE_PLAYING && !replayActive &&
            !animating && !popAnimating &&
            !(G.mode == MODE_PVC && G.player == 2)) {
            TickTimer(STEP_MS);
        }

        if (G.mode == MODE_PVC && G.state == STATE_PLAYING && !replayActive &&
            G.player == 2 && !animating && !popAnimating && !gAIHasMove) {
            AIRequestMove();
        }
        AIUpdate();
        if (gAIHasMove) {
            int col = gAILastMove;
            gAIHasMove = 0;
            if (!animating && !popAnimating &&
                G.mode == MODE_PVC && G.player == 2 &&
                col >= 0 && CanDrop(col)) {
                G.selectedCol = col;
                StartDropAnim(col);
            }
        }

        if (G.state == STATE_FINISHED && G.winner != 0) {
            pulse += 0.12f;
            if (pulse > 6.2831853f) pulse = 0;
        }
    }

    if (statusTimer > 0) statusTimer--;
    glutPostRedisplay();
    glutTimerFunc(STEP_MS, Timer, 0);
}

void HumanDrop(int col) {
    if (G.state != STATE_PLAYING || replayActive || paused) return;
    if (animating || popAnimating) return;
    if (G.mode == MODE_PVC && G.player == 2) return; 
    if (!DropPiece(col)) { SetStatusSafe("Column is full!"); return; }
    StartDropAnim(col);
}

void HumanPop(int col) {
    if (G.state != STATE_PLAYING || replayActive || paused) return;
    if (animating || popAnimating) return;
    if (G.mode == MODE_PVC && G.player == 2) return;
    if (G.variant != VARIANT_POP_OUT) {
        SetStatusSafe("Pop Out is off. Press V to select it before the round.");
        return;
    }
    if (!CanPop(col)) {
        SetStatusSafe("Cannot pop: empty column or opponent's disc.");
        return;
    }
    StartPopAnim(col);
    popCol = col;
    PopOut(col); 
}

void ContinueAction() {
    if (G.state != STATE_FINISHED || replayActive) return;
    ContinueAfterRound();
    for (int i = 0; i < 4; i++) winR[i] = winC[i] = -1;
}

void Keyboard(unsigned char key, int x, int y) {
    switch (key) {
    case 27: exit(0); 

    case ' ':
    case '\r':
        if (!gameStarted) { StartGameFromSetup(); }
        else if (G.state == STATE_FINISHED) {
            if (G.matchOver) { StartMatch(); SetStatusSafe("New match"); }
            else ContinueAction();
        } else {
            HumanDrop(G.selectedCol);
        }
        break;

    case 'h': case 'H':
        if (!gameStarted) break;
        hintActive = !hintActive;
        if (hintActive) {
            HintCompute(hintLabels);
            SetStatusSafe("Hints on: WIN / LOSE / ? above columns (H hides)");
        } else {
            SetStatusSafe("Hints off");
        }
        break;

    case 'v': case 'V':
        if (!gameStarted) break;
        if (G.totalMoves > 0 || G.state != STATE_PLAYING) {
            SetStatusSafe("Variant can only change before the round starts.");
            break;
        }
        G.variant = (G.variant == VARIANT_STANDARD) ? VARIANT_POP_OUT : VARIANT_STANDARD;
        SetStatusSafe(G.variant == VARIANT_STANDARD ? "Variant: Standard"
                                                    : "Variant: Pop Out");
        break;

    case 'o': case 'O':
        HumanPop(G.selectedCol);
        break;

    case 'u': case 'U':
        if (!animating && !popAnimating) { Undo(); SetStatusSafe("Undo"); }
        break;

    case 'y': case 'Y':
        if (!animating && !popAnimating) { Redo(); SetStatusSafe("Redo"); }
        break;

    case 'j': case 'J':
        if (replayActive) { ExitReplay(); SetStatusSafe("Replay off"); }
        else if (historyCount > 0) { EnterReplay(); SetStatusSafe("Replay on"); }
        else SetStatusSafe("No moves to replay yet.");
        break;

    case '[': ReplayStep(-1); break;
    case ']': ReplayStep(1); break;

    case 's': case 'S':
        if (!gameStarted) break;
        if (SaveGame("connect4_save.txt")) SetStatusSafe("Game saved to connect4_save.txt");
        else SetStatusSafe("Save failed.");
        break;

    case 'l': case 'L':
        if (!gameStarted) break;
        if (LoadGame("connect4_save.txt")) {
            SetStatusSafe("Game loaded from connect4_save.txt");
            for (int i = 0; i < 4; i++) winR[i] = winC[i] = -1;
            animating = 0; popAnimating = 0; gAIHasMove = 0;
            AIInit(gAIStats.level ? gAIStats.level : AI_DEEP);
        } else SetStatusSafe("Load failed: file missing or invalid.");
        break;

    case 'p': case 'P':
        paused = !paused;
        SetStatusSafe(paused ? "Paused" : "Resumed");
        break;

    case 'r': case 'R':
        if (!gameStarted) break;
        if (G.matchOver) { StartMatch(); SetStatusSafe("New match"); }
        else { ResetRound(); SetStatusSafe("Round restarted"); }
        animating = 0; popAnimating = 0; gAIHasMove = 0;
        for (int i = 0; i < 4; i++) winR[i] = winC[i] = -1;
        break;

    case 'g': case 'G':
        use3D = !use3D;
        if (use3D) glEnable(GL_DEPTH_TEST);
        else glDisable(GL_DEPTH_TEST);
        SetStatusSafe(use3D ? "3D view (A/D rotate camera)" : "2D view");
        break;

    case 'a': case 'A':
        if (use3D) camAngle -= 6.0f; 
        break;
    case 'd': case 'D':
        if (use3D) camAngle += 6.0f;
        break;
    }
    glutPostRedisplay();
}

void SpecialKey(int key, int x, int y) {
    switch (key) {
    case GLUT_KEY_LEFT:
        if (G.selectedCol > 0) G.selectedCol--;
        break;
    case GLUT_KEY_RIGHT:
        if (G.selectedCol < COLS - 1) G.selectedCol++;
        break;
    case GLUT_KEY_DOWN:
        HumanDrop(G.selectedCol);
        break;
    }
    glutPostRedisplay();
}

int PickColumn3D(int mx, int my) {
    GLdouble model[16], proj[16];
    GLint vp[4];
    glGetDoublev(GL_MODELVIEW_MATRIX, model);
    glGetDoublev(GL_PROJECTION_MATRIX, proj);
    glGetIntegerv(GL_VIEWPORT, vp);
    GLdouble nx, ny, nz, fx, fy, fz;

    int gy = vp[3] - 1 - my;
    gluUnProject((GLdouble)mx, (GLdouble)gy, 0.0, model, proj, vp, &nx, &ny, &nz);
    gluUnProject((GLdouble)mx, (GLdouble)gy, 1.0, model, proj, vp, &fx, &fy, &fz);
    double dx = fx - nx, dz = fz - nz;
    (void)dx;
    if (fabs(dz) < 1e-9) return -1;
    double t = (0.3 - nz) / dz;
    if (t < 0) return -1;
    double hx = nx + t * dx;
    int col = (int)floor((hx - X0) / SPACING + 0.5);
    if (col < 0 || col >= COLS) return -1;
    return col;
}

void Mouse(int button, int mouseState, int x, int y) {
    if (button != GLUT_LEFT_BUTTON || mouseState != GLUT_DOWN) return;

    if (!gameStarted) {
        int item = SetupHitTest(x, y);
        if (item != SETUP_NONE) {
            ApplySetupSelection(item);
            glutPostRedisplay();
        }
        return;
    }

    if (BackBtnHitTest(x, y)) {
        BackToSetup();
        glutPostRedisplay();
        return;
    }

    if (G.state == STATE_FINISHED && !replayActive && !use3D) {
        float wx, wy;
        WindowToWorld(x, y, wx, wy);
        if (wx >= 380 && wx <= 620 && wy >= 325 && wy <= 390) {
            if (G.matchOver) { StartMatch(); SetStatusSafe("New match"); }
            else ContinueAction();
            glutPostRedisplay();
            return;
        }
        return;
    }
    if (replayActive || paused) return;

    if (use3D) {
        int col = PickColumn3D(x, y);
        if (col >= 0) {
            G.selectedCol = col;
            HumanDrop(col);
        }
        glutPostRedisplay();
        return;
    }

    float wx, wy;
    WindowToWorld(x, y, wx, wy);
    if (wy >= BOTTOM - 16 && wy <= TOP + 60) {
        int col = ColumnAtWorld(wx);
        if (col >= 0) {
            G.selectedCol = col;
            HumanDrop(col);
        }
    }
}

void MouseMove(int x, int y) {
    if (!gameStarted) {
        int item = SetupHitTest(x, y);
        if (item != setupHover) {
            setupHover = item;
            glutPostRedisplay();
        }
        return;
    }

    int hover = BackBtnHitTest(x, y);
    if (hover != backBtnHover) {
        backBtnHover = hover;
        glutPostRedisplay();
    }

    if (replayActive || paused) return;

    if (use3D) {
        int col = PickColumn3D(x, y);
        if (col >= 0 && col != G.selectedCol) {
            G.selectedCol = col;
            glutPostRedisplay();
        }
        return;
    }

    float wx, wy;
    WindowToWorld(x, y, wx, wy);
    int col = ColumnAtWorld(wx);
    if (col >= 0 && col != G.selectedCol) {
        G.selectedCol = col;
        glutPostRedisplay();
    }
}

void Reshape(int width, int height) {
    if (width <= 0 || height <= 0) return;
    winWidth = width; winHeight = height;
    glViewport(0, 0, width, height);

    viewScale = fminf((float)width / W, (float)height / H);
    viewOffX = (width - W * viewScale) * 0.5f;
    viewOffY = (height - H * viewScale) * 0.5f;

    if (!use3D) {
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        glOrtho(-viewOffX / viewScale, (width - viewOffX) / viewScale,
                -viewOffY / viewScale, (height - viewOffY) / viewScale, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    }
    glutPostRedisplay();
}
