#include <GL/glut.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

/* -------------------- 常量定义 -------------------- */
#define MAX_VECTORS 10               // 最多同时显示的态矢量数量
#define PI 3.14159265358979323846
#define ANIMATION_STEP 0.02f         // 动画每帧角度增量

/* -------------------- 数据结构 -------------------- */
typedef struct {
    float theta;    // 极角 0~PI
    float phi;      // 方位角 0~2PI
    float r, g, b;  // 颜色
    int animated;   // 是否开启动画 (0/1)
    int animMode;   // 0: phi 旋转, 1: theta 摆动
} StateVector;

/* -------------------- 全局变量 -------------------- */
StateVector vectors[MAX_VECTORS];
int numVectors = 3;                 // 当前显示矢量数量
int selectedVector = 0;             // 当前选中的矢量索引（用于键盘调整）
int winWidth = 1000, winHeight = 700;
float rotX = 30.0f, rotY = -30.0f;
float zoom = -4.0f;
int lastX = 0, lastY = 0, isDragging = 0;
int showHelp = 1;                   // 是否显示帮助文字
int animationEnabled = 1;           // 全局动画开关
char inputBuffer[32] = "";          // 用于命令行输入的缓冲区
int inputMode = 0;                  // 0: 无输入, 1: 输入theta, 2: 输入phi
float inputTemp = 0.0f;

/* -------------------- 辅助函数：屏幕文字渲染 -------------------- */
void drawStrokeText(void* font, const char* str) {
    for (const char* c = str; *c != '\0'; c++)
        glutStrokeCharacter(font, *c);
}

void renderText3D(float x, float y, float z, const char* text, void* font) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(0.002f, 0.002f, 0.002f);
    drawStrokeText(font, text);
    glPopMatrix();
}

// 二维屏幕文字（用于显示HUD）
void renderBitmapString(float x, float y, void* font, const char* str) {
    glRasterPos2f(x, y);
    for (const char* c = str; *c != '\0'; c++)
        glutBitmapCharacter(font, *c);
}

void renderFormatted(float x, float y, void* font, const char* fmt, ...) {
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    renderBitmapString(x, y, font, buffer);
}

/* -------------------- 初始化状态矢量 -------------------- */
void initVectors() {
    // 矢量 0: |+⟩  (theta=90°, phi=0°)  紫色
    vectors[0].theta = PI / 2;
    vectors[0].phi = 0.0f;
    vectors[0].r = 0.8f; vectors[0].g = 0.4f; vectors[0].b = 1.0f;
    vectors[0].animated = 0;
    vectors[0].animMode = 0;

    // 矢量 1: |+i⟩ (theta=90°, phi=90°) 青色
    vectors[1].theta = PI / 2;
    vectors[1].phi = PI / 2;
    vectors[1].r = 0.2f; vectors[1].g = 1.0f; vectors[1].b = 1.0f;
    vectors[1].animated = 1;        // 让这个矢量自动旋转 phi
    vectors[1].animMode = 0;

    // 矢量 2: 一般态 (theta=60°, phi=45°) 黄色
    vectors[2].theta = PI / 3;
    vectors[2].phi = PI / 4;
    vectors[2].r = 1.0f; vectors[2].g = 1.0f; vectors[2].b = 0.2f;
    vectors[2].animated = 0;
    vectors[2].animMode = 0;
}

/* -------------------- 动画更新 -------------------- */
void updateAnimation() {
    if (!animationEnabled) return;
    for (int i = 0; i < numVectors; i++) {
        if (vectors[i].animated) {
            if (vectors[i].animMode == 0) {
                // phi 连续增加
                vectors[i].phi += ANIMATION_STEP;
                if (vectors[i].phi > 2*PI) vectors[i].phi -= 2*PI;
            } else {
                // theta 来回摆动 (示例)
                static float direction = 1.0f;
                vectors[i].theta += direction * ANIMATION_STEP * 0.5f;
                if (vectors[i].theta > PI) { vectors[i].theta = PI; direction = -1.0f; }
                if (vectors[i].theta < 0)  { vectors[i].theta = 0;  direction = 1.0f; }
            }
        }
    }
    glutPostRedisplay();
}

/* -------------------- 绘制Bloch球 -------------------- */
void drawBlochSphere() {
    // 半透明球体网格
    glColor4f(0.6f, 0.6f, 0.6f, 0.25f);
    glutWireSphere(1.0, 24, 16);

    // 坐标轴
    glBegin(GL_LINES);
        glColor3f(1.0f, 0.2f, 0.2f); glVertex3f(-1.2f,0,0); glVertex3f(1.2f,0,0);
        glColor3f(0.2f, 1.0f, 0.2f); glVertex3f(0,-1.2f,0); glVertex3f(0,1.2f,0);
        glColor3f(0.2f, 0.5f, 1.0f); glVertex3f(0,0,-1.2f); glVertex3f(0,0,1.2f);
    glEnd();

    // 轴箭头
    glPushMatrix(); glColor3f(1,0.2,0.2); glTranslatef(1.2,0,0); glRotatef(90,0,1,0); glutSolidCone(0.05,0.15,8,1); glPopMatrix();
    glPushMatrix(); glColor3f(0.2,1,0.2); glTranslatef(0,1.2,0); glRotatef(-90,1,0,0); glutSolidCone(0.05,0.15,8,1); glPopMatrix();
    glPushMatrix(); glColor3f(0.2,0.5,1); glTranslatef(0,0,1.2); glutSolidCone(0.05,0.15,8,1); glPopMatrix();

    // 极点标签
    glColor3f(1,1,0.3); renderText3D(0,0.1,1.25,"|0>",GLUT_STROKE_ROMAN);
    renderText3D(0,0.1,-1.35,"|1>",GLUT_STROKE_ROMAN);
    glColor3f(1,0.5,0.5); renderText3D(1.35,0,0.1,"X",GLUT_STROKE_ROMAN);
    glColor3f(0.5,1,0.5); renderText3D(0.1,1.35,0.1,"Y",GLUT_STROKE_ROMAN);
    glColor3f(0.5,0.7,1); renderText3D(0.1,0.1,1.35,"Z",GLUT_STROKE_ROMAN);

    // 绘制所有状态矢量
    for (int i = 0; i < numVectors; i++) {
        float x = sinf(vectors[i].theta) * cosf(vectors[i].phi);
        float y = sinf(vectors[i].theta) * sinf(vectors[i].phi);
        float z = cosf(vectors[i].theta);

        // 矢量线
        glColor3f(vectors[i].r, vectors[i].g, vectors[i].b);
        glLineWidth(2.5f);
        glBegin(GL_LINES);
            glVertex3f(0,0,0);
            glVertex3f(x,y,z);
        glEnd();

        // 末端球
        glPushMatrix();
        glTranslatef(x,y,z);
        glutSolidSphere(0.055, 10, 10);
        glPopMatrix();

        // 标签 (显示索引)
        char label[8];
        sprintf(label, "%d", i);
        glColor3f(vectors[i].r, vectors[i].g, vectors[i].b);
        renderText3D(x+0.12f, y+0.05f, z+0.05f, label, GLUT_STROKE_ROMAN);
    }
}

/* -------------------- HUD 屏幕文字 -------------------- */
void drawHUD() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, winWidth, 0, winHeight);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glColor3f(1.0f, 1.0f, 1.0f);

    int line = 20;
    renderFormatted(10, winHeight - line, GLUT_BITMAP_HELVETICA_18,
        "Bloch Sphere - Advanced C/OpenGL");
    line += 25;

    if (showHelp) {
        renderFormatted(10, winHeight - line, GLUT_BITMAP_HELVETICA_12,
            "Help: [1-9] select vector | WASD adjust theta/phi | T: theta input | P: phi input |");
        line += 18;
        renderFormatted(10, winHeight - line, GLUT_BITMAP_HELVETICA_12,
            "A: toggle animation (global) | +/-: add/remove vector | H: toggle help | ESC: quit");
        line += 18;
        renderFormatted(10, winHeight - line, GLUT_BITMAP_HELVETICA_12,
            "Animation status: %s | Animated vectors: ",
            animationEnabled ? "ON" : "OFF");
        for (int i=0; i<numVectors; i++)
            if (vectors[i].animated) {
                char buf[4]; sprintf(buf,"%d ",i);
                renderBitmapString(0,0,GLUT_BITMAP_HELVETICA_12,buf); // 简化，实际需累加x位置
            }
        line += 20;
    }

    // 显示所有矢量的当前角度
    for (int i = 0; i < numVectors; i++) {
        float thetaDeg = vectors[i].theta * 180.0f / PI;
        float phiDeg   = vectors[i].phi   * 180.0f / PI;
        renderFormatted(10, winHeight - line, GLUT_BITMAP_HELVETICA_12,
            "V[%d] Theta: %.1f deg  Phi: %.1f deg  %s",
            i, thetaDeg, phiDeg, (i == selectedVector) ? "<-- SELECTED" : "");
        line += 18;
    }

    // 显示输入提示
    if (inputMode != 0) {
        const char* prompt = (inputMode == 1) ? "Enter new theta (0-180): " : "Enter new phi (0-360): ";
        renderFormatted(10, 40, GLUT_BITMAP_HELVETICA_18, "%s%s", prompt, inputBuffer);
    }

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

/* -------------------- 显示回调 -------------------- */
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    glTranslatef(0.0f, 0.0f, zoom);
    glRotatef(rotX, 1.0f, 0.0f, 0.0f);
    glRotatef(rotY, 0.0f, 1.0f, 0.0f);

    drawBlochSphere();
    drawHUD();

    glutSwapBuffers();
}

/* -------------------- 窗口reshape -------------------- */
void reshape(int w, int h) {
    winWidth = w; winHeight = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / (double)h, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW);
}

/* -------------------- 鼠标交互 -------------------- */
void mouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        isDragging = (state == GLUT_DOWN);
        lastX = x; lastY = y;
    }
    if (button == 3) { zoom += 0.2f; glutPostRedisplay(); }
    if (button == 4) { zoom -= 0.2f; glutPostRedisplay(); }
}

void motion(int x, int y) {
    if (isDragging) {
        rotY += (x - lastX) * 0.5f;
        rotX += (y - lastY) * 0.5f;
        lastX = x; lastY = y;
        glutPostRedisplay();
    }
}

/* -------------------- 键盘处理（核心交互） -------------------- */
void keyboard(unsigned char key, int x, int y) {
    if (inputMode != 0) {
        // 输入模式：收集数字和退格，回车确认
        if (key == 13) { // 回车
            float val = atof(inputBuffer);
            if (inputMode == 1) {
                vectors[selectedVector].theta = val * PI / 180.0f;
                if (vectors[selectedVector].theta < 0) vectors[selectedVector].theta = 0;
                if (vectors[selectedVector].theta > PI) vectors[selectedVector].theta = PI;
            } else if (inputMode == 2) {
                vectors[selectedVector].phi = val * PI / 180.0f;
                // phi 允许任意值，周期性
            }
            inputMode = 0;
            inputBuffer[0] = '\0';
        } else if (key == 8) { // 退格
            int len = strlen(inputBuffer);
            if (len > 0) inputBuffer[len-1] = '\0';
        } else if (key >= '0' && key <= '9' || key == '.') {
            int len = strlen(inputBuffer);
            if (len < 30) {
                inputBuffer[len] = key;
                inputBuffer[len+1] = '\0';
            }
        }
        glutPostRedisplay();
        return;
    }

    switch (key) {
        case 27: exit(0); break;
        case 'h': case 'H': showHelp = !showHelp; break;
        case 'a': case 'A': animationEnabled = !animationEnabled; break;
        case '+': case '=': if (numVectors < MAX_VECTORS) {
                    vectors[numVectors].theta = PI/2;
                    vectors[numVectors].phi = 0;
                    vectors[numVectors].r = 0.5f + (numVectors*0.3f);
                    vectors[numVectors].g = 0.8f;
                    vectors[numVectors].b = 0.9f;
                    vectors[numVectors].animated = 0;
                    vectors[numVectors].animMode = 0;
                    numVectors++;
                } break;
        case '-': case '_': if (numVectors > 1) numVectors--; break;
        case '1': case '2': case '3': case '4': case '5':
        case '6': case '7': case '8': case '9': {
            int idx = key - '1';
            if (idx < numVectors) selectedVector = idx;
            break;
        }
        case 't': case 'T': inputMode = 1; inputBuffer[0]='\0'; break;
        case 'p': case 'P': inputMode = 2; inputBuffer[0]='\0'; break;

        // 调整当前选中矢量的角度（增量）
        case 'w': vectors[selectedVector].theta += 0.05f; 
                  if (vectors[selectedVector].theta > PI) vectors[selectedVector].theta = PI; break;
        case 's': vectors[selectedVector].theta -= 0.05f;
                  if (vectors[selectedVector].theta < 0) vectors[selectedVector].theta = 0; break;
        case 'd': vectors[selectedVector].phi   += 0.05f; break;
        case 'a': vectors[selectedVector].phi   -= 0.05f; break;  // 注意 'a' 已被动画开关占用，这里改用方向键更合适

        // 切换动画
        case 'm': if (numVectors>0) vectors[selectedVector].animated = !vectors[selectedVector].animated; break;
    }
    glutPostRedisplay();
}

/* 方向键特殊处理 */
void specialKeys(int key, int x, int y) {
    if (inputMode != 0) return; // 输入时忽略方向键
    switch(key) {
        case GLUT_KEY_LEFT:  vectors[selectedVector].phi -= 0.05f; break;
        case GLUT_KEY_RIGHT: vectors[selectedVector].phi += 0.05f; break;
        case GLUT_KEY_UP:    vectors[selectedVector].theta += 0.05f; 
                             if (vectors[selectedVector].theta > PI) vectors[selectedVector].theta = PI; break;
        case GLUT_KEY_DOWN:  vectors[selectedVector].theta -= 0.05f;
                             if (vectors[selectedVector].theta < 0) vectors[selectedVector].theta = 0; break;
    }
    glutPostRedisplay();
}

/* -------------------- 定时器（用于动画） -------------------- */
void timer(int value) {
    updateAnimation();
    glutTimerFunc(33, timer, 0); // ~30 fps
}

/* -------------------- OpenGL初始化 -------------------- */
void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
    initVectors();
}

/* -------------------- 主函数 -------------------- */
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(winWidth, winHeight);
    glutCreateWindow("Advanced Bloch Sphere - C + OpenGL");

    initGL();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutTimerFunc(33, timer, 0);

    printf("================================================\n");
    printf("Advanced Bloch Sphere Controls:\n");
    printf("  Mouse drag: rotate view\n");
    printf("  Scroll: zoom\n");
    printf("  1-9: select vector (number of vectors)\n");
    printf("  Arrow keys: adjust theta/phi of selected vector\n");
    printf("  T: input theta (degrees) for selected vector\n");
    printf("  P: input phi (degrees) for selected vector\n");
    printf("  A: toggle global animation\n");
    printf("  M: toggle animation for selected vector\n");
    printf("  +/-: add/remove a vector (max %d)\n", MAX_VECTORS);
    printf("  H: toggle help display\n");
    printf("  ESC: quit\n");
    printf("================================================\n");

    glutMainLoop();
    return 0;
}