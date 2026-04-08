// Compile with: g++ -o bloch_advanced bloch_advanced.cpp -lglut -lGLU -lGL -lGLEW -lm
// Requires Dear ImGui and cJSON integrated (see instructions below)

#include <GL/glut.h>
#include <GL/glew.h>    // For OpenGL 2.0+ (ImGui backend)
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <vector>

// Dear ImGui
#include "imgui.h"
#include "imgui_impl_glut.h"
#include "imgui_impl_opengl2.h"

// cJSON (for save/load)
#include "cJSON.h"

// -------------------- 常量 --------------------
#define PI 3.14159265358979323846
#define MAX_VECTORS 20
#define TRAIL_LENGTH 500          // 每个矢量最多保存的历史点数

// -------------------- 数据结构 --------------------
struct StateVector {
    float theta;        // 极角 0~PI
    float phi;          // 方位角
    float r, g, b;      // 颜色
    bool animated;
    int animMode;       // 0: phi旋转, 1: theta摆动
    float animSpeed;
    int trailLength;    // 实际显示轨迹长度
    std::vector<float> trailX, trailY, trailZ;  // 历史坐标
};

// -------------------- 全局变量 --------------------
std::vector<StateVector> g_Vectors;
int g_SelectedVector = 0;
bool g_AnimationEnabled = true;
bool g_ShowTrails = true;
bool g_ShowGreatArc = false;
int g_GreatArcIdx1 = 0, g_GreatArcIdx2 = 1;  // 大圆弧连接的两个矢量索引

float g_RotX = 30.0f, g_RotY = -30.0f, g_Zoom = -4.0f;
int g_WinWidth = 1280, g_WinHeight = 720;
int g_LastX = 0, g_LastY = 0;
bool g_Dragging = false;
bool g_ShowImGui = true;

// 轨迹点数组大小限制
const int MAX_TRAIL_POINTS = TRAIL_LENGTH;

// -------------------- 函数声明 --------------------
void initVectors();
void updateAnimation();
void drawBlochSphere();
void drawTrails();
void drawGreatArc();
void renderText3D(float x, float y, float z, const char* text, void* font);
void saveConfiguration(const char* filename);
void loadConfiguration(const char* filename);
void rebuildTrails(); // 重置轨迹

// -------------------- 辅助函数 --------------------
void renderText3D(float x, float y, float z, const char* text, void* font) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(0.002f, 0.002f, 0.002f);
    for (const char* c = text; *c; c++)
        glutStrokeCharacter(font, *c);
    glPopMatrix();
}

// 初始化默认矢量
void initVectors() {
    g_Vectors.clear();
    StateVector v;
    v.theta = PI/2; v.phi = 0; v.r=0.8f; v.g=0.4f; v.b=1.0f;
    v.animated = false; v.animMode = 0; v.animSpeed = 0.02f;
    v.trailLength = MAX_TRAIL_POINTS;
    g_Vectors.push_back(v);

    v.theta = PI/2; v.phi = PI/2; v.r=0.2f; v.g=1.0f; v.b=1.0f;
    v.animated = true; v.animMode = 0;
    g_Vectors.push_back(v);

    v.theta = PI/3; v.phi = PI/4; v.r=1.0f; v.g=1.0f; v.b=0.2f;
    v.animated = false;
    g_Vectors.push_back(v);

    rebuildTrails();
}

// 清空并重建轨迹（用于加载配置后）
void rebuildTrails() {
    for (auto& vec : g_Vectors) {
        vec.trailX.clear();
        vec.trailY.clear();
        vec.trailZ.clear();
    }
}

// 添加当前矢量位置到轨迹
void addTrailPoint(StateVector& vec, float x, float y, float z) {
    vec.trailX.push_back(x);
    vec.trailY.push_back(y);
    vec.trailZ.push_back(z);
    if ((int)vec.trailX.size() > MAX_TRAIL_POINTS) {
        vec.trailX.erase(vec.trailX.begin());
        vec.trailY.erase(vec.trailY.begin());
        vec.trailZ.erase(vec.trailZ.begin());
    }
    vec.trailLength = vec.trailX.size();
}

// 动画更新
void updateAnimation() {
    if (!g_AnimationEnabled) return;
    for (auto& vec : g_Vectors) {
        if (vec.animated) {
            if (vec.animMode == 0) {
                vec.phi += vec.animSpeed;
                if (vec.phi > 2*PI) vec.phi -= 2*PI;
            } else {
                static float dir = 1.0f;
                vec.theta += dir * vec.animSpeed * 0.5f;
                if (vec.theta > PI) { vec.theta = PI; dir = -1.0f; }
                if (vec.theta < 0)  { vec.theta = 0; dir = 1.0f; }
            }
        }
    }
}

// 绘制Bloch球体、坐标轴、矢量
void drawBlochSphere() {
    // 半透明球体网格
    glColor4f(0.6f, 0.6f, 0.6f, 0.25f);
    glutWireSphere(1.0, 24, 16);

    // 坐标轴
    glBegin(GL_LINES);
        glColor3f(1,0.2,0.2); glVertex3f(-1.2,0,0); glVertex3f(1.2,0,0);
        glColor3f(0.2,1,0.2); glVertex3f(0,-1.2,0); glVertex3f(0,1.2,0);
        glColor3f(0.2,0.5,1); glVertex3f(0,0,-1.2); glVertex3f(0,0,1.2);
    glEnd();

    // 轴箭头
    glPushMatrix(); glColor3f(1,0.2,0.2); glTranslatef(1.2,0,0); glRotatef(90,0,1,0); glutSolidCone(0.05,0.15,8,1); glPopMatrix();
    glPushMatrix(); glColor3f(0.2,1,0.2); glTranslatef(0,1.2,0); glRotatef(-90,1,0,0); glutSolidCone(0.05,0.15,8,1); glPopMatrix();
    glPushMatrix(); glColor3f(0.2,0.5,1); glTranslatef(0,0,1.2); glutSolidCone(0.05,0.15,8,1); glPopMatrix();

    // 极点标签
    glColor3f(1,1,0.3);
    renderText3D(0,0.1,1.25,"|0>",GLUT_STROKE_ROMAN);
    renderText3D(0,0.1,-1.35,"|1>",GLUT_STROKE_ROMAN);
    glColor3f(1,0.5,0.5); renderText3D(1.35,0,0.1,"X",GLUT_STROKE_ROMAN);
    glColor3f(0.5,1,0.5); renderText3D(0.1,1.35,0.1,"Y",GLUT_STROKE_ROMAN);
    glColor3f(0.5,0.7,1); renderText3D(0.1,0.1,1.35,"Z",GLUT_STROKE_ROMAN);

    // 绘制矢量（先画线，再画球）
    for (size_t i = 0; i < g_Vectors.size(); i++) {
        auto& v = g_Vectors[i];
        float x = sinf(v.theta) * cosf(v.phi);
        float y = sinf(v.theta) * sinf(v.phi);
        float z = cosf(v.theta);

        // 保存轨迹点
        if (g_ShowTrails)
            addTrailPoint(g_Vectors[i], x, y, z);

        // 矢量线
        glColor3f(v.r, v.g, v.b);
        glLineWidth(2.5f);
        glBegin(GL_LINES);
            glVertex3f(0,0,0);
            glVertex3f(x,y,z);
        glEnd();

        // 末端小球
        glPushMatrix();
        glTranslatef(x,y,z);
        glutSolidSphere(0.055, 10, 10);
        glPopMatrix();

        // 标签
        char label[8];
        sprintf(label, "%zu", i);
        renderText3D(x+0.12f, y+0.05f, z+0.05f, label, GLUT_STROKE_ROMAN);
    }
}

// 绘制所有矢量的历史轨迹
void drawTrails() {
    if (!g_ShowTrails) return;
    glLineWidth(2.0f);
    for (size_t i = 0; i < g_Vectors.size(); i++) {
        auto& v = g_Vectors[i];
        if (v.trailX.size() < 2) continue;
        glColor4f(v.r*0.8f, v.g*0.8f, v.b*0.8f, 0.6f);
        glBegin(GL_LINE_STRIP);
        for (size_t j = 0; j < v.trailX.size(); j++) {
            glVertex3f(v.trailX[j], v.trailY[j], v.trailZ[j]);
        }
        glEnd();
    }
}

// 绘制两个矢量之间的大圆弧
void drawGreatArc() {
    if (!g_ShowGreatArc) return;
    if (g_GreatArcIdx1 >= (int)g_Vectors.size() || g_GreatArcIdx2 >= (int)g_Vectors.size()) return;
    if (g_GreatArcIdx1 == g_GreatArcIdx2) return;

    StateVector& v1 = g_Vectors[g_GreatArcIdx1];
    StateVector& v2 = g_Vectors[g_GreatArcIdx2];

    // 计算两个方向向量
    float x1 = sinf(v1.theta)*cosf(v1.phi), y1 = sinf(v1.theta)*sinf(v1.phi), z1 = cosf(v1.theta);
    float x2 = sinf(v2.theta)*cosf(v2.phi), y2 = sinf(v2.theta)*sinf(v2.phi), z2 = cosf(v2.theta);

    // 计算夹角
    float dot = x1*x2 + y1*y2 + z1*z2;
    if (dot > 1.0f) dot = 1.0f;
    if (dot < -1.0f) dot = -1.0f;
    float angle = acosf(dot);

    // 插值绘制圆弧
    const int steps = 50;
    glColor3f(1.0f, 1.0f, 1.0f);
    glLineWidth(2.5f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / steps;
        // 球面线性插值 (slerp)
        float sinAngle = sinf(angle);
        if (sinAngle < 1e-6) {
            // 向量相同或相反，直接线性插值
            glVertex3f(x1*(1-t)+x2*t, y1*(1-t)+y2*t, z1*(1-t)+z2*t);
        } else {
            float w1 = sinf((1-t)*angle) / sinAngle;
            float w2 = sinf(t*angle) / sinAngle;
            glVertex3f(w1*x1 + w2*x2, w1*y1 + w2*y2, w1*z1 + w2*z2);
        }
    }
    glEnd();
}

// -------------------- 保存/加载配置 (JSON) --------------------
void saveConfiguration(const char* filename) {
    cJSON* root = cJSON_CreateObject();
    cJSON* vecArray = cJSON_CreateArray();
    for (auto& v : g_Vectors) {
        cJSON* obj = cJSON_CreateObject();
        cJSON_AddNumberToObject(obj, "theta", v.theta);
        cJSON_AddNumberToObject(obj, "phi", v.phi);
        cJSON_AddNumberToObject(obj, "r", v.r);
        cJSON_AddNumberToObject(obj, "g", v.g);
        cJSON_AddNumberToObject(obj, "b", v.b);
        cJSON_AddBoolToObject(obj, "animated", v.animated);
        cJSON_AddNumberToObject(obj, "animMode", v.animMode);
        cJSON_AddNumberToObject(obj, "animSpeed", v.animSpeed);
        cJSON_AddItemToArray(vecArray, obj);
    }
    cJSON_AddItemToObject(root, "vectors", vecArray);
    char* jsonStr = cJSON_Print(root);
    FILE* f = fopen(filename, "w");
    if (f) {
        fprintf(f, "%s", jsonStr);
        fclose(f);
    }
    cJSON_Delete(root);
    free(jsonStr);
}

void loadConfiguration(const char* filename) {
    FILE* f = fopen(filename, "r");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* data = (char*)malloc(len+1);
    fread(data, 1, len, f);
    data[len] = '\0';
    fclose(f);

    cJSON* root = cJSON_Parse(data);
    if (root) {
        cJSON* vecArray = cJSON_GetObjectItem(root, "vectors");
        if (vecArray && cJSON_IsArray(vecArray)) {
            g_Vectors.clear();
            int count = cJSON_GetArraySize(vecArray);
            for (int i = 0; i < count; i++) {
                cJSON* obj = cJSON_GetArrayItem(vecArray, i);
                StateVector v;
                v.theta = (float)cJSON_GetObjectItem(obj, "theta")->valuedouble;
                v.phi   = (float)cJSON_GetObjectItem(obj, "phi")->valuedouble;
                v.r = (float)cJSON_GetObjectItem(obj, "r")->valuedouble;
                v.g = (float)cJSON_GetObjectItem(obj, "g")->valuedouble;
                v.b = (float)cJSON_GetObjectItem(obj, "b")->valuedouble;
                v.animated = cJSON_IsTrue(cJSON_GetObjectItem(obj, "animated"));
                v.animMode = cJSON_GetObjectItem(obj, "animMode")->valueint;
                v.animSpeed = (float)cJSON_GetObjectItem(obj, "animSpeed")->valuedouble;
                v.trailLength = MAX_TRAIL_POINTS;
                g_Vectors.push_back(v);
            }
        }
        cJSON_Delete(root);
    }
    free(data);
    rebuildTrails();
}

// -------------------- ImGui 界面 --------------------
void drawImGui() {
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplGLUT_NewFrame();

    ImGui::Begin("Bloch Sphere Control Panel", &g_ShowImGui, ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::Text("Global Settings");
    ImGui::Checkbox("Animation", &g_AnimationEnabled);
    ImGui::Checkbox("Show Trails", &g_ShowTrails);
    ImGui::Checkbox("Show Great Arc", &g_ShowGreatArc);
    if (g_ShowGreatArc) {
        ImGui::SliderInt("Arc Vector 1", &g_GreatArcIdx1, 0, (int)g_Vectors.size()-1);
        ImGui::SliderInt("Arc Vector 2", &g_GreatArcIdx2, 0, (int)g_Vectors.size()-1);
    }

    ImGui::Separator();

    // 矢量管理
    static char newName[32] = "";
    ImGui::Text("Vectors (%d)", (int)g_Vectors.size());
    if (ImGui::Button("Add Vector")) {
        StateVector v;
        v.theta = PI/2; v.phi = 0; v.r = 0.5f; v.g = 0.8f; v.b = 0.9f;
        v.animated = false; v.animMode = 0; v.animSpeed = 0.02f;
        v.trailLength = MAX_TRAIL_POINTS;
        g_Vectors.push_back(v);
        g_SelectedVector = (int)g_Vectors.size()-1;
    }
    ImGui::SameLine();
    if (ImGui::Button("Remove Last") && g_Vectors.size() > 1) {
        g_Vectors.pop_back();
        if (g_SelectedVector >= (int)g_Vectors.size()) g_SelectedVector = (int)g_Vectors.size()-1;
    }

    ImGui::Separator();

    if (g_SelectedVector >= 0 && g_SelectedVector < (int)g_Vectors.size()) {
        auto& v = g_Vectors[g_SelectedVector];
        ImGui::Text("Selected Vector %d", g_SelectedVector);
        float thetaDeg = v.theta * 180.0f / PI;
        float phiDeg = v.phi * 180.0f / PI;
        if (ImGui::SliderFloat("Theta (deg)", &thetaDeg, 0.0f, 180.0f))
            v.theta = thetaDeg * PI / 180.0f;
        if (ImGui::SliderFloat("Phi (deg)", &phiDeg, 0.0f, 360.0f))
            v.phi = phiDeg * PI / 180.0f;
        ImGui::ColorEdit3("Color", &v.r);
        ImGui::Checkbox("Animated", &v.animated);
        if (v.animated) {
            ImGui::RadioButton("Rotate Phi", &v.animMode, 0); ImGui::SameLine();
            ImGui::RadioButton("Swing Theta", &v.animMode, 1);
            ImGui::SliderFloat("Speed", &v.animSpeed, 0.001f, 0.1f);
        }

        if (ImGui::Button("Clear Trail")) {
            v.trailX.clear(); v.trailY.clear(); v.trailZ.clear();
        }
    }

    ImGui::Separator();
    ImGui::Text("Save/Load Configuration");
    static char filename[256] = "bloch_config.json";
    ImGui::InputText("Filename", filename, sizeof(filename));
    if (ImGui::Button("Save")) saveConfiguration(filename);
    ImGui::SameLine();
    if (ImGui::Button("Load")) loadConfiguration(filename);

    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}

// -------------------- GLUT 回调 --------------------
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    glTranslatef(0, 0, g_Zoom);
    glRotatef(g_RotX, 1, 0, 0);
    glRotatef(g_RotY, 0, 1, 0);

    drawGreatArc();
    drawTrails();
    drawBlochSphere();

    // ImGui 绘制（在3D之上）
    drawImGui();

    glutSwapBuffers();
}

void reshape(int w, int h) {
    g_WinWidth = w; g_WinHeight = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w/h, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW);

    ImGui_ImplGLUT_ReshapeFunc(w, h);
}

void mouse(int button, int state, int x, int y) {
    ImGui_ImplGLUT_MouseFunc(button, state, x, y);
    if (ImGui::GetIO().WantCaptureMouse) return;

    if (button == GLUT_LEFT_BUTTON) {
        g_Dragging = (state == GLUT_DOWN);
        g_LastX = x; g_LastY = y;
    }
    if (button == 3) { g_Zoom += 0.2f; glutPostRedisplay(); }
    if (button == 4) { g_Zoom -= 0.2f; glutPostRedisplay(); }
}

void motion(int x, int y) {
    ImGui_ImplGLUT_MotionFunc(x, y);
    if (ImGui::GetIO().WantCaptureMouse) return;

    if (g_Dragging) {
        g_RotY += (x - g_LastX) * 0.5f;
        g_RotX += (y - g_LastY) * 0.5f;
        g_LastX = x; g_LastY = y;
        glutPostRedisplay();
    }
}

void keyboard(unsigned char key, int x, int y) {
    ImGui_ImplGLUT_KeyboardFunc(key, x, y);
    if (ImGui::GetIO().WantCaptureKeyboard) return;

    if (key == 27) exit(0);
    if (key == ' ') g_ShowImGui = !g_ShowImGui;
    glutPostRedisplay();
}

void special(int key, int x, int y) {
    ImGui_ImplGLUT_SpecialFunc(key, x, y);
}

void timer(int value) {
    updateAnimation();
    glutPostRedisplay();
    glutTimerFunc(33, timer, 0);
}

// -------------------- 初始化 --------------------
void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.08f, 0.08f, 0.12f, 1.0f);

    // 初始化 Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();
    ImGui_ImplGLUT_Init();
    ImGui_ImplOpenGL2_Init();

    initVectors();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(g_WinWidth, g_WinHeight);
    glutCreateWindow("Bloch Sphere - Advanced with ImGui");

    glewInit(); // 可选，但ImGui backend可能需要

    initGL();

    // GLUT callbacks
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(special);
    glutTimerFunc(33, timer, 0);

    glutMainLoop();

    // Cleanup
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplGLUT_Shutdown();
    ImGui::DestroyContext();

    return 0;
}