/*
 * Minecraft Clone - Single C File
 * Compile (Linux/macOS): gcc -o minecraft minecraft_single.c -lglfw -lGL -lGLU -lm
 * Compile (Windows MinGW): gcc -o minecraft.exe minecraft_single.c -lglfw3 -lopengl32 -lglu32 -lm
 * Dependencies: GLFW 3.x
 */

#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// ====================== 配置常量 ======================
#define WORLD_SIZE_X 16
#define WORLD_SIZE_Y 8
#define WORLD_SIZE_Z 16
#define MAX_SELECT_DIST 5.0f
#define MOVE_SPEED 5.0f
#define MOUSE_SENSITIVITY 0.1f

// ====================== 方块类型 ======================
typedef enum {
    BLOCK_AIR = 0,
    BLOCK_GRASS,
    BLOCK_DIRT,
    BLOCK_STONE,
    BLOCK_BRICK,
    BLOCK_COUNT
} BlockType;

// 方块颜色 (固定管线用)
const float blockColors[BLOCK_COUNT][3] = {
    {0,0,0},            // AIR (不可见)
    {0.2f, 0.8f, 0.2f}, // GRASS
    {0.6f, 0.4f, 0.1f}, // DIRT
    {0.5f, 0.5f, 0.5f}, // STONE
    {0.7f, 0.3f, 0.2f}  // BRICK
};

// ====================== 世界数据 ======================
unsigned char world[WORLD_SIZE_Y][WORLD_SIZE_Z][WORLD_SIZE_X]; // [y][z][x]

// ====================== 玩家状态 ======================
typedef struct {
    float x, y, z;
    float pitch, yaw;   // 角度制
    float frontX, frontY, frontZ;
} Player;

Player player = {8.0f, 5.0f, 8.0f, 0.0f, -90.0f};

// 鼠标控制
float lastMouseX = 400, lastMouseY = 300;
int firstMouse = 1;

// 窗口尺寸
int winWidth = 1024, winHeight = 768;

// 方块选择结果
typedef struct {
    int hit;            // 是否击中
    int bx, by, bz;     // 击中的方块坐标
    int face;           // 击中的面 0:左 1:右 2:下 3:上 4:后 5:前
} RaycastResult;

// ====================== 函数声明 ======================
void initWorld();
void updateCameraVectors();
void processInput(GLFWwindow* window, float deltaTime);
RaycastResult raycast(float maxDist);
void placeBlock(RaycastResult res);
void breakBlock(RaycastResult res);
void drawBlock(float x, float y, float z, BlockType type);
void drawWorld();
void drawAxes();
void drawCrosshair();
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);

// ====================== 世界初始化 ======================
void initWorld() {
    // 清空为空气
    memset(world, 0, sizeof(world));

    // 生成基础地形：最底层为基岩（石头），上面覆盖草和土
    for (int z = 0; z < WORLD_SIZE_Z; z++) {
        for (int x = 0; x < WORLD_SIZE_X; x++) {
            // 地面高度基于简单的正弦噪声
            int h = 2 + (int)(2.0f * sinf(x * 0.8f) * cosf(z * 0.6f));
            for (int y = 0; y < WORLD_SIZE_Y; y++) {
                if (y == 0) world[y][z][x] = BLOCK_STONE;          // 最底层石头
                else if (y < h - 1) world[y][z][x] = BLOCK_DIRT;   // 中间土
                else if (y == h - 1) world[y][z][x] = BLOCK_GRASS; // 表面草
                else world[y][z][x] = BLOCK_AIR;                   // 空气
            }
        }
    }
    // 添加一些装饰方块
    world[3][5][5] = BLOCK_BRICK;
    world[4][5][5] = BLOCK_BRICK;
    world[3][6][5] = BLOCK_STONE;
    world[3][5][6] = BLOCK_STONE;
}

// ====================== 摄像机方向更新 ======================
void updateCameraVectors() {
    float pitchRad = player.pitch * (M_PI / 180.0f);
    float yawRad = player.yaw * (M_PI / 180.0f);
    player.frontX = cosf(yawRad) * cosf(pitchRad);
    player.frontY = sinf(pitchRad);
    player.frontZ = sinf(yawRad) * cosf(pitchRad);
    // 归一化
    float len = sqrtf(player.frontX*player.frontX + player.frontY*player.frontY + player.frontZ*player.frontZ);
    player.frontX /= len;
    player.frontY /= len;
    player.frontZ /= len;
}

// ====================== 射线投射（选择方块） ======================
RaycastResult raycast(float maxDist) {
    RaycastResult res = {0};
    float step = 0.1f;
    float dx = player.frontX * step;
    float dy = player.frontY * step;
    float dz = player.frontZ * step;
    float curX = player.x, curY = player.y, curZ = player.z;
    int lastBX = -1, lastBY = -1, lastBZ = -1;

    for (float t = 0; t < maxDist; t += step) {
        int bx = (int)floorf(curX);
        int by = (int)floorf(curY);
        int bz = (int)floorf(curZ);
        if (bx >= 0 && bx < WORLD_SIZE_X && by >= 0 && by < WORLD_SIZE_Y && bz >= 0 && bz < WORLD_SIZE_Z) {
            if (world[by][bz][bx] != BLOCK_AIR) {
                res.hit = 1;
                res.bx = bx; res.by = by; res.bz = bz;
                // 确定面 (比较前后位置)
                if (lastBX != -1) {
                    if (lastBX < bx) res.face = 0; // 左
                    else if (lastBX > bx) res.face = 1; // 右
                    else if (lastBY < by) res.face = 2; // 下
                    else if (lastBY > by) res.face = 3; // 上
                    else if (lastBZ < bz) res.face = 4; // 后
                    else if (lastBZ > bz) res.face = 5; // 前
                }
                return res;
            }
            lastBX = bx; lastBY = by; lastBZ = bz;
        }
        curX += dx; curY += dy; curZ += dz;
    }
    return res;
}

// ====================== 放置/破坏方块 ======================
void placeBlock(RaycastResult res) {
    if (!res.hit) return;
    int nx = res.bx, ny = res.by, nz = res.bz;
    switch (res.face) {
        case 0: nx--; break; // 左
        case 1: nx++; break; // 右
        case 2: ny--; break; // 下
        case 3: ny++; break; // 上
        case 4: nz--; break; // 后
        case 5: nz++; break; // 前
    }
    // 检查边界且不与玩家位置重叠
    if (nx >= 0 && nx < WORLD_SIZE_X && ny >= 0 && ny < WORLD_SIZE_Y && nz >= 0 && nz < WORLD_SIZE_Z) {
        int px = (int)floorf(player.x), py = (int)floorf(player.y), pz = (int)floorf(player.z);
        if (!(nx == px && ny == py && nz == pz)) {
            world[ny][nz][nx] = BLOCK_BRICK; // 放置砖块
        }
    }
}

void breakBlock(RaycastResult res) {
    if (res.hit) {
        world[res.by][res.bz][res.bx] = BLOCK_AIR;
    }
}

// ====================== 绘制单个方块 ======================
void drawBlock(float x, float y, float z, BlockType type) {
    if (type == BLOCK_AIR) return;
    float r = blockColors[type][0];
    float g = blockColors[type][1];
    float b = blockColors[type][2];
    // 根据面调整亮度以增强立体感
    float dark = 0.7f, light = 1.0f;

    glPushMatrix();
    glTranslatef(x + 0.5f, y + 0.5f, z + 0.5f);

    glBegin(GL_QUADS);
    // 前面 (Z+)
    glColor3f(r*light, g*light, b*light);
    glVertex3f(-0.5f, -0.5f,  0.5f);
    glVertex3f( 0.5f, -0.5f,  0.5f);
    glVertex3f( 0.5f,  0.5f,  0.5f);
    glVertex3f(-0.5f,  0.5f,  0.5f);
    // 后面 (Z-)
    glColor3f(r*dark, g*dark, b*dark);
    glVertex3f( 0.5f, -0.5f, -0.5f);
    glVertex3f(-0.5f, -0.5f, -0.5f);
    glVertex3f(-0.5f,  0.5f, -0.5f);
    glVertex3f( 0.5f,  0.5f, -0.5f);
    // 左面 (X-)
    glColor3f(r*0.8f, g*0.8f, b*0.8f);
    glVertex3f(-0.5f, -0.5f, -0.5f);
    glVertex3f(-0.5f, -0.5f,  0.5f);
    glVertex3f(-0.5f,  0.5f,  0.5f);
    glVertex3f(-0.5f,  0.5f, -0.5f);
    // 右面 (X+)
    glColor3f(r*0.9f, g*0.9f, b*0.9f);
    glVertex3f( 0.5f, -0.5f,  0.5f);
    glVertex3f( 0.5f, -0.5f, -0.5f);
    glVertex3f( 0.5f,  0.5f, -0.5f);
    glVertex3f( 0.5f,  0.5f,  0.5f);
    // 上面 (Y+)
    glColor3f(r, g, b);
    glVertex3f(-0.5f,  0.5f,  0.5f);
    glVertex3f( 0.5f,  0.5f,  0.5f);
    glVertex3f( 0.5f,  0.5f, -0.5f);
    glVertex3f(-0.5f,  0.5f, -0.5f);
    // 下面 (Y-)
    glColor3f(r*0.6f, g*0.6f, b*0.6f);
    glVertex3f(-0.5f, -0.5f, -0.5f);
    glVertex3f( 0.5f, -0.5f, -0.5f);
    glVertex3f( 0.5f, -0.5f,  0.5f);
    glVertex3f(-0.5f, -0.5f,  0.5f);
    glEnd();

    glPopMatrix();
}

// ====================== 绘制世界 ======================
void drawWorld() {
    for (int y = 0; y < WORLD_SIZE_Y; y++) {
        for (int z = 0; z < WORLD_SIZE_Z; z++) {
            for (int x = 0; x < WORLD_SIZE_X; x++) {
                BlockType type = world[y][z][x];
                if (type != BLOCK_AIR) {
                    drawBlock((float)x, (float)y, (float)z, type);
                }
            }
        }
    }
}

// ====================== 绘制坐标轴 ======================
void drawAxes() {
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    // X (红)
    glColor3f(1,0,0); glVertex3f(0,0,0); glVertex3f(10,0,0);
    // Y (绿)
    glColor3f(0,1,0); glVertex3f(0,0,0); glVertex3f(0,10,0);
    // Z (蓝)
    glColor3f(0,0,1); glVertex3f(0,0,0); glVertex3f(0,0,10);
    glEnd();
}

// ====================== 绘制准星 ======================
void drawCrosshair() {
    // 简单的 2D 十字线绘制（使用固定管线的正交投影）
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, winWidth, 0, winHeight);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    glColor3f(1,1,1);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(winWidth/2 - 10, winHeight/2);
    glVertex2f(winWidth/2 + 10, winHeight/2);
    glVertex2f(winWidth/2, winHeight/2 - 10);
    glVertex2f(winWidth/2, winHeight/2 + 10);
    glEnd();

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

// ====================== 输入处理 ======================
void processInput(GLFWwindow* window, float deltaTime) {
    float speed = MOVE_SPEED * deltaTime;
    // 移动
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
        player.x += player.frontX * speed;
        player.z += player.frontZ * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
        player.x -= player.frontX * speed;
        player.z -= player.frontZ * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        float rightX = player.frontZ;
        float rightZ = -player.frontX;
        player.x -= rightX * speed;
        player.z -= rightZ * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
        float rightX = player.frontZ;
        float rightZ = -player.frontX;
        player.x += rightX * speed;
        player.z += rightZ * speed;
    }
    // 飞行上下 (空格/左Shift)
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) player.y += speed;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) player.y -= speed;

    // 边界限制
    if (player.x < 0.5f) player.x = 0.5f;
    if (player.x > WORLD_SIZE_X - 0.5f) player.x = WORLD_SIZE_X - 0.5f;
    if (player.y < 0.5f) player.y = 0.5f;
    if (player.y > WORLD_SIZE_Y - 0.5f) player.y = WORLD_SIZE_Y - 0.5f;
    if (player.z < 0.5f) player.z = 0.5f;
    if (player.z > WORLD_SIZE_Z - 0.5f) player.z = WORLD_SIZE_Z - 0.5f;
}

// ====================== 鼠标回调 ======================
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = 0;
    }
    float xoffset = xpos - lastMouseX;
    float yoffset = lastMouseY - ypos; // 反转Y轴
    lastMouseX = xpos;
    lastMouseY = ypos;

    xoffset *= MOUSE_SENSITIVITY;
    yoffset *= MOUSE_SENSITIVITY;

    player.yaw += xoffset;
    player.pitch += yoffset;

    if (player.pitch > 89.0f) player.pitch = 89.0f;
    if (player.pitch < -89.0f) player.pitch = -89.0f;

    updateCameraVectors();
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (action == GLFW_PRESS) {
        RaycastResult res = raycast(MAX_SELECT_DIST);
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            breakBlock(res);
        } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            placeBlock(res);
        }
    }
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    winWidth = width;
    winHeight = height;
    glViewport(0, 0, width, height);
}

// ====================== 主函数 ======================
int main() {
    // 初始化 GLFW
    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        return -1;
    }

    GLFWwindow* window = glfwCreateWindow(winWidth, winHeight, "Minecraft Clone - Single C File", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // OpenGL 设置
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.5f, 0.8f, 1.0f, 1.0f); // 天空蓝

    // 初始化世界和玩家
    srand(time(NULL));
    initWorld();
    updateCameraVectors();

    float lastFrame = glfwGetTime();
    float deltaTime = 0.0f;

    // 主循环
    while (!glfwWindowShouldClose(window)) {
        float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window, deltaTime);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 设置 3D 投影
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluPerspective(70.0, (double)winWidth / winHeight, 0.1, 100.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        // 摄像机
        gluLookAt(player.x, player.y, player.z,
                  player.x + player.frontX, player.y + player.frontY, player.z + player.frontZ,
                  0.0f, 1.0f, 0.0f);

        // 绘制世界和坐标轴
        drawWorld();
        drawAxes();

        // 绘制准星
        drawCrosshair();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}