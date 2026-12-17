#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <gl/gl.h>
#include <gl/glut.h>

const int ROWS = 6, COLS = 7;
const int W = 1000, H = 800;
const float CELL = 88.0f, LEFT = 192.0f, BOTTOM = 105.0f;
const float RIGHT = LEFT + COLS * CELL, TOP = BOTTOM + ROWS * CELL;
const float RADIUS = 33.0f;

int board[ROWS][COLS] = { 0 }; 
int state = 1;                 
int player = 1, winner = 0, moves = 0;
int selectedCol = 3, animating = 0, animRow = -1, animCol = -1, animPlayer = 0;
float animY = 0.0f, pulse = 0.0f;
int winRows[4], winCols[4];
int winWidth = W, winHeight = H;

void Display();
void Timer(int value);
void Keyboard(unsigned char key, int x, int y);
void SpecialKey(int key, int x, int y);
void Mouse(int button, int mouseState, int x, int y);
void MouseMove(int x, int y);
void Reshape(int width, int height);
void ResetRound();
void DropPiece(int col);
int CheckWin(int row, int col, int who);
int CheckDirection(int row, int col, int who, int dr, int dc);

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

void DrawTurn() {
    if (player == 1) glColor3f(1.0f, 0.48f, 0.48f);
    else glColor3f(1.0f, 0.86f, 0.35f);
    if (state == 1) {
        if (player == 1) CenterText(500, 727, "RED PLAYER'S TURN", GLUT_BITMAP_HELVETICA_18);
        else CenterText(500, 727, "YELLOW PLAYER'S TURN", GLUT_BITMAP_HELVETICA_18);
    }
}

void DrawBoard() {
    glColor3f(0.10f, 0.29f, 0.65f); Rect(LEFT - 16, BOTTOM - 16, RIGHT + 16, TOP + 16);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
        float x = LEFT + c * CELL + CELL / 2, y = BOTTOM + r * CELL + CELL / 2;
        glColor3f(0.035f, 0.075f, 0.16f); Circle(x, y, RADIUS + 1);
        if (board[r][c]) Token(x, y, board[r][c]);
    }
    if (state == 2 && winner != 0) {
        glLineWidth(4); glColor3f(1, 1, 1);
        for (int i = 0; i < 4; i++) {
            float x = LEFT + winCols[i] * CELL + CELL / 2;
            float y = BOTTOM + winRows[i] * CELL + CELL / 2;
            CircleOutline(x, y, RADIUS + 6 + (sinf(pulse) + 1) * 2);
        }
        glLineWidth(1);
    }
    if (animating) Token(LEFT + animCol * CELL + CELL / 2, animY, animPlayer);
    else if (state == 1 && selectedCol >= 0 && selectedCol < COLS) {
        int full = 1;
        for (int r = 0; r < ROWS; r++) if (board[r][selectedCol] == 0) full = 0;
        if (!full) {
            float x = LEFT + selectedCol * CELL + CELL / 2;
            if (player == 1) glColor3f(0.93f, 0.16f, 0.19f);
            else glColor3f(1.0f, 0.78f, 0.12f);
            Circle(x, TOP + 23, RADIUS - 2);
        }
    }
}

void DrawFinished() {
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.015f, 0.025f, 0.06f, 0.78f);
    Rect(LEFT - 16, BOTTOM - 16, RIGHT + 16, TOP + 16); glDisable(GL_BLEND);
    if (winner == 1) glColor3f(1.0f, 0.48f, 0.48f);
    else if (winner == 2) glColor3f(1.0f, 0.86f, 0.35f);
    else glColor3f(0.92f, 0.95f, 1.0f);
    if (winner == 1) CenterText(500, 440, "RED PLAYER WINS!", GLUT_BITMAP_TIMES_ROMAN_24);
    else if (winner == 2) CenterText(500, 440, "YELLOW PLAYER WINS!", GLUT_BITMAP_TIMES_ROMAN_24);
    else CenterText(500, 440, "IT'S A DRAW!", GLUT_BITMAP_TIMES_ROMAN_24);
    Button(380, 325, 620, 390, "PLAY AGAIN");
    glColor3f(0.88f, 0.91f, 0.97f);
    CenterText(500, 285, "Press R to restart or click PLAY AGAIN.", GLUT_BITMAP_HELVETICA_12);
}

void Display() {
    glClearColor(0.035f, 0.055f, 0.10f, 1); glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glColor3f(0.92f, 0.95f, 1.0f);
    CenterText(500, 770, "CONNECT FOUR", GLUT_BITMAP_TIMES_ROMAN_24);
    DrawTurn(); DrawBoard();
    glColor3f(0.58f, 0.66f, 0.78f);
    CenterText(500, 45, "Click a column or use LEFT / RIGHT + SPACE", GLUT_BITMAP_HELVETICA_12);
    if (state == 2) DrawFinished();
    glutSwapBuffers();
}

void ResetRound() {
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) board[r][c] = 0;
    player = 1; winner = 0; moves = 0; selectedCol = 3;
    animating = 0; animRow = animCol = -1; animPlayer = 0; pulse = 0;
    for (int i = 0; i < 4; i++) winRows[i] = winCols[i] = -1;
    state = 1; glutPostRedisplay();
}

void DropPiece(int col) {
    if (state != 1 || animating || col < 0 || col >= COLS) return;
    int row = -1;
    for (int r = 0; r < ROWS; r++) if (board[r][col] == 0) { row = r; break; }
    if (row == -1) return;
    selectedCol = col; animRow = row; animCol = col; animPlayer = player;
    animY = TOP + 25; animating = 1; glutPostRedisplay();
}

int CheckDirection(int row, int col, int who, int dr, int dc) {
    int nr[3], nc[3], lineR[7], lineC[7], nNeg = 0, count = 0;
    for (int step = 1; step <= 3; step++) {
        int r = row - dr * step, c = col - dc * step;
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS || board[r][c] != who) break;
        nr[nNeg] = r; nc[nNeg] = c; nNeg++;
    }
    for (int i = nNeg - 1; i >= 0; i--) { lineR[count] = nr[i]; lineC[count] = nc[i]; count++; }
    int pivot = count;
    lineR[count] = row; lineC[count] = col; count++;
    for (int step = 1; step <= 3; step++) {
        int r = row + dr * step, c = col + dc * step;
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS || board[r][c] != who) break;
        lineR[count] = r; lineC[count] = c; count++;
    }
    if (count < 4) return 0;
    int start = pivot - 3;
    if (start < 0) start = 0;
    if (start > count - 4) start = count - 4;
    for (int i = 0; i < 4; i++) { winRows[i] = lineR[start + i]; winCols[i] = lineC[start + i]; }
    return 1;
}

int CheckWin(int row, int col, int who) {
    return CheckDirection(row, col, who, 0, 1) || CheckDirection(row, col, who, 1, 0) ||
           CheckDirection(row, col, who, 1, 1) || CheckDirection(row, col, who, 1, -1);
}

void Timer(int value) {
    if (animating) {
        float targetY = BOTTOM + animRow * CELL + CELL / 2;
        animY -= 18;
        if (animY <= targetY) {
            animY = targetY; board[animRow][animCol] = animPlayer; moves++;
            if (CheckWin(animRow, animCol, animPlayer)) { winner = animPlayer; state = 2; }
            else if (moves == ROWS * COLS) { winner = 0; state = 2; }
            else player = (player == 1) ? 2 : 1;
            animating = 0; animRow = animCol = -1; animPlayer = 0;
        }
    }
    if (state == 2 && winner != 0) { pulse += 0.12f; if (pulse > 6.2831853f) pulse = 0; }
    glutPostRedisplay(); glutTimerFunc(16, Timer, 0);
}

void Keyboard(unsigned char key, int x, int y) {
    if (key == 27) exit(0);
    if (key == 'r' || key == 'R') { ResetRound(); return; }
    if (state == 1 && !animating && (key == ' ' || key == 13)) DropPiece(selectedCol);
}

void SpecialKey(int key, int x, int y) {
    if (state != 1 || animating) return;
    if (key == GLUT_KEY_LEFT && selectedCol > 0) selectedCol--;
    if (key == GLUT_KEY_RIGHT && selectedCol < COLS - 1) selectedCol++;
    glutPostRedisplay();
}

void Mouse(int button, int mouseState, int x, int y) {
    if (button != GLUT_LEFT_BUTTON || mouseState != GLUT_DOWN) return;
    float wx = x * (float)W / winWidth, wy = (winHeight - y) * (float)H / winHeight;
    if (state == 2) {
        if (wx >= 380 && wx <= 620 && wy >= 325 && wy <= 390) ResetRound();
        return;
    }
    if (state == 1 && !animating && wx >= LEFT && wx < RIGHT && wy >= BOTTOM - 16 && wy <= TOP + 16)
        DropPiece((int)((wx - LEFT) / CELL));
}

void MouseMove(int x, int y) {
    if (state != 1 || animating) return;
    float wx = x * (float)W / winWidth;
    if (wx >= LEFT && wx < RIGHT) { selectedCol = (int)((wx - LEFT) / CELL); glutPostRedisplay(); }
}

void Reshape(int width, int height) {
    if (width <= 0 || height <= 0) return;
    winWidth = width; winHeight = height; glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, 0, H, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity(); glutPostRedisplay();
}

int main(int argc, char* argv[]) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(100, 60); glutInitWindowSize(W, H);
    glutCreateWindow("Connect Four - Two Players");
    glutDisplayFunc(Display); glutKeyboardFunc(Keyboard); glutSpecialFunc(SpecialKey);
    glutMouseFunc(Mouse); glutPassiveMotionFunc(MouseMove); glutReshapeFunc(Reshape);
    glutTimerFunc(16, Timer, 0);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, 0, H, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glutMainLoop();
    return 0;
}
