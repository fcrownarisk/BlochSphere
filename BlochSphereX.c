#include <GL/glut.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* 状态矢量参数（球坐标） */
float theta = 1.5708f;  /* 90° = π/2，指向赤道 */
float phi   = 0.0f;     /* 0°，沿 X 轴正方向 */

/* 窗口尺寸 */
int winWidth = 800, winHeight = 600;

/* 摄像机视角参数 */
float rotX = 30.0f, rotY = -30.0f;
float zoom = -4.0f;

/* 字体渲染辅助函数 */
void drawStrokeText(void* font, const char* str) {
    for (const char* c = str; *c != '\0'; c++) {
        glutStrokeCharacter(font, *c);
    }
}

/* 在指定位置绘制三维文本 */
void renderText3D(float x, float y, float z, const char* text, void* font) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(0.002f, 0.002f, 0.002f);
    drawStrokeText(font, text);
    glPopMatrix();
}

/* 绘制 Bloch 球 */
void drawBlochSphere() {
    /* 绘制半透明球体网格 */
    glColor4f(0.7f, 0.7f, 0.7f, 0.3f);
    glutWireSphere(1.0, 24, 16);

    /* 绘制坐标轴 (X=红, Y=绿, Z=蓝) */
    glBegin(GL_LINES);
        /* X 轴 */
        glColor3f(1.0f, 0.2f, 0.2f);
        glVertex3f(-1.2f, 0.0f, 0.0f);
        glVertex3f( 1.2f, 0.0f, 0.0f);
        /* Y 轴 */
        glColor3f(0.2f, 1.0f, 0.2f);
        glVertex3f(0.0f, -1.2f, 0.0f);
        glVertex3f(0.0f,  1.2f, 0.0f);
        /* Z 轴 */
        glColor3f(0.2f, 0.5f, 1.0f);
        glVertex3f(0.0f, 0.0f, -1.2f);
        glVertex3f(0.0f, 0.0f,  1.2f);
    glEnd();

    /* 绘制轴箭头（简单圆锥） */
    glPushMatrix();
        glColor3f(1.0f, 0.2f, 0.2f);
        glTranslatef(1.2f, 0.0f, 0.0f);
        glRotatef(90, 0, 1, 0);
        glutSolidCone(0.05, 0.15, 8, 1);
    glPopMatrix();
    glPushMatrix();
        glColor3f(0.2f, 1.0f, 0.2f);
        glTranslatef(0.0f, 1.2f, 0.0f);
        glRotatef(-90, 1, 0, 0);
        glutSolidCone(0.05, 0.15, 8, 1);
    glPopMatrix();
    glPushMatrix();
        glColor3f(0.2f, 0.5f, 1.0f);
        glTranslatef(0.0f, 0.0f, 1.2f);
        glutSolidCone(0.05, 0.15, 8, 1);
    glPopMatrix();

    /* 绘制 |0⟩ 和 |1⟩ 标记 (Z 轴正负极点) */
    glColor3f(0.9f, 0.9f, 0.0f);
    renderText3D(0.0f, 0.1f, 1.25f, "|0>", GLUT_STROKE_ROMAN);
    renderText3D(0.0f, 0.1f, -1.35f, "|1>", GLUT_STROKE_ROMAN);

    /* 绘制 X, Y 轴标签 */
    glColor3f(1.0f, 0.5f, 0.5f);
    renderText3D(1.35f, 0.0f, 0.1f, "X", GLUT_STROKE_ROMAN);
    glColor3f(0.5f, 1.0f, 0.5f);
    renderText3D(0.1f, 1.35f, 0.1f, "Y", GLUT_STROKE_ROMAN);
    glColor3f(0.5f, 0.7f, 1.0f);
    renderText3D(0.1f, 0.1f, 1.35f, "Z", GLUT_STROKE_ROMAN);

    /* 计算状态矢量在笛卡尔坐标中的位置 */
    float x = sinf(theta) * cosf(phi);
    float y = sinf(theta) * sinf(phi);
    float z = cosf(theta);

    /* 绘制状态矢量（紫色箭头） */
    glColor3f(0.8f, 0.4f, 1.0f);
    glLineWidth(3.0f);
    glBegin(GL_LINES);
        glVertex3f(0.0f, 0.0f, 0.0f);
        glVertex3f(x, y, z);
    glEnd();

    /* 在矢量末端绘制小球 */
    glPushMatrix();
        glTranslatef(x, y, z);
        glColor3f(1.0f, 0.2f, 0.2f);
        glutSolidSphere(0.06, 10, 10);
    glPopMatrix();

    /* 绘制状态标签 */
    char label[20];
    sprintf(label, "(%.2f, %.2f)", theta, phi);
    glColor3f(1.0f, 1.0f, 1.0f);
    renderText3D(x + 0.15f, y + 0.1f, z + 0.1f, label, GLUT_STROKE_ROMAN);
}

/* 显示回调 */
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    /* 设置摄像机 */
    glTranslatef(0.0f, 0.0f, zoom);
    glRotatef(rotX, 1.0f, 0.0f, 0.0f);
    glRotatef(rotY, 0.0f, 1.0f, 0.0f);

    /* 绘制场景 */
    drawBlochSphere();

    glutSwapBuffers();
}

/* 窗口大小变化回调 */
void reshape(int w, int h) {
    winWidth = w; winHeight = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / (double)h, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW);
}

/* 鼠标拖拽旋转 */
int lastX = 0, lastY = 0;
int isDragging = 0;

void mouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) {
            isDragging = 1;
            lastX = x;
            lastY = y;
        } else {
            isDragging = 0;
        }
    }
    /* 滚轮缩放 */
    if (button == 3) { zoom += 0.2f; glutPostRedisplay(); }
    if (button == 4) { zoom -= 0.2f; glutPostRedisplay(); }
}

void motion(int x, int y) {
    if (isDragging) {
        rotY += (x - lastX) * 0.5f;
        rotX += (y - lastY) * 0.5f;
        lastX = x;
        lastY = y;
        glutPostRedisplay();
    }
}

/* 键盘交互：按方向键改变 theta/phi */
void keyboard(unsigned char key, int x, int y) {
    switch (key) {
        case 27: exit(0); break;  /* ESC 退出 */
        case 'a': phi   += 0.1f; break;
        case 'd': phi   -= 0.1f; break;
        case 'w': theta += 0.1f; break;
        case 's': theta -= 0.1f; break;
    }
    /* 限制 theta 范围 [0, π] */
    if (theta < 0.0f) theta = 0.0f;
    if (theta > 3.14159f) theta = 3.14159f;
    glutPostRedisplay();
}

/* 初始化 OpenGL */
void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);  /* 深色背景 */
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(winWidth, winHeight);
    glutCreateWindow("Bloch Sphere - C + OpenGL");

    initGL();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutKeyboardFunc(keyboard);

    glutMainLoop();
    return 0;
}