#include "Game.h"
#include "Graphics.h"
#include "AI.h"
#include <gl/gl.h>
#include <gl/glu.h>
#include <gl/glut.h>

int main(int argc, char* argv[]) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowPosition(100, 60);
    glutInitWindowSize(W, H);
    glutCreateWindow("Connect Four");

    GameInit();
    AIInit(AI_DEEP);

    glutDisplayFunc(Display);
    glutKeyboardFunc(Keyboard);
    glutSpecialFunc(SpecialKey);
    glutMouseFunc(Mouse);
    glutPassiveMotionFunc(MouseMove);
    glutReshapeFunc(Reshape);

    glutTimerFunc(16, Timer, 0);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, W, 0, H, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glutMainLoop();
    return 0;
}
