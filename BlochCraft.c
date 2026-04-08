/*
 * BlochCraft - Minecraft-style building on a Bloch Sphere
 * Compile (Linux/macOS): gcc -o blochcraft bloch_craft.c -lglfw -lGL -lGLU -lm
 * Compile (Windows MinGW): gcc -o blochcraft.exe bloch_craft.c -lglfw3 -lopengl32 -lglu32 -lm
 *
 * Controls:
 *   WASD          - move along the sphere surface (relative to view)
 *   Space / Shift - move up/down (change altitude/radius)
 *   Mouse         - look around (pitch/yaw relative to surface normal)
 *   Left Click    - break block
 *   Right Click   - place block
 *   R             - reset to default position
 *   ESC           - quit
 */

#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// ====================== 常量 ======================
#define PI 3.14159265358979323846f
#define SPHERE_RADIUS 5.0f               // Bloch 球半径
#define MAX_BLOCKS 2048                  // 最大方块数量（动态数组）
#define MOVE_SPEED 2.5f
#define MOUSE_SENSITIVITY 0.1f
#define GRAVITY_STRENGTH 9.8f
#define PLAYER_HEIGHT 1.0f               // 玩家高度（相对于球面）
#define BLOCK_SIZE 0.5f                  // 方块大小（相对于球半径）

// 方块类型
typedef enum {
    BLOCK_AIR = 0,
    BLOCK_GRASS,
    BLOCK_DIRT,
    BLOCK_STONE,
    BLOCK_BRICK,
    BLOCK_COUNT
} BlockType;

const float blockColors[BLOCK_COUNT][3] = {
    {0,0,0},            // AIR
    {0.2f, 0.8f, 0.2f}, // GRASS
    {0.6f, 0.4f, 0.1f}, // DIRT
    {0.5f, 0.5f, 0.5f}, // STONE
    {0.7f, 0.3f, 0.2f}  // BRICK
};

// ====================== 数据结构 ======================
typedef struct {
    float theta;    // 极角 0~PI
    float phi;      // 方位角 0~2PI
    float r;        // 半径（通常为 SPHERE_RADIUS）
    BlockType type;
} Block;

// 玩家状态
typedef struct {
    float theta;    // 极角（从北极向下的角度）
    float phi;      // 方位角
    float radius;   // 距离球心的距离
    float yaw;      // 水平视角（相对切线）
    float pitch;    // 垂直视角
} Player;

// 世界数据
Block* blocks = NULL;
int blockCount = 0;
int blockCapacity = 0;

Player player = {PI/2, 0, SPHERE_RADIUS + 0.5f, 0, 0};

// 窗口与鼠标
int winWidth = 1280, winHeight = 720;
float lastMouseX, lastMouseY;
int firstMouse = 1;
int mouseCaptured = 1;

// 方块选择结果
typedef struct {
    int hit;
    int blockIndex;     // 击中的方块在数组中的索引，-1表示球面本身
    float nx, ny, nz;   // 击中点的法向量（用于放置新方块）
    float hitX, hitY, hitZ;
} RaycastResult;

// ====================== 数学辅助函数 ======================
void sphericalToCartesian(float theta, float phi, float r, float* x, float* y, float* z) {
    *x = r * sinf(theta) * cosf(phi);
    *y = r * cosf(theta);
    *z = r * sinf(theta) * sinf(phi);
}

void cartesianToSpherical(float x, float y, float z, float* theta, float* phi, float* r) {
    *r = sqrtf(x*x + y*y + z*z);
    *theta = acosf(y / *r);
    *phi = atan2f(z, x);
    if (*phi < 0) *phi += 2*PI;
}

// 获取球面上一点的法向量（归一化的位置向量）
void getNormal(float x, float y, float z, float* nx, float* ny, float* nz) {
    float len = sqrtf(x*x + y*y + z*z);
    if (len > 0) {
        *nx = x / len;
        *ny = y / len;
        *nz = z / len;
    } else {
        *nx = 0; *ny = 1; *nz = 0;
    }
}

// 计算球面上两点之间的大圆距离（弧度）
float greatCircleDist(float theta1, float phi1, float theta2, float phi2) {
    float dx = sinf(theta1)*cosf(phi1) - sinf(theta2)*cosf(phi2);
    float dy = cosf(theta1) - cosf(theta2);
    float dz = sinf(theta1)*sinf(phi1) - sinf(theta2)*sinf(phi2);
    float chord = sqrtf(dx*dx + dy*dy + dz*dz);
    return 2.0f * asinf(chord * 0.5f);
}

// ====================== 方块管理 ======================
void addBlock(float theta, float phi, float r, BlockType type) {
    if (blockCount >= blockCapacity) {
        blockCapacity = blockCapacity == 0 ? 256 : blockCapacity * 2;
        blocks = realloc(blocks, blockCapacity * sizeof(Block));
    }
    blocks[blockCount].theta = theta;
    blocks[blockCount].phi = phi;
    blocks[blockCount].r = r;
    blocks[blockCount].type = type;
    blockCount++;
}

void removeBlock(int index) {
    if (index < 0 || index >= blockCount) return;
    memmove(&blocks[index], &blocks[index+1], (blockCount - index - 1) * sizeof(Block));
    blockCount--;
}

// 初始化一些示例方块（围绕球面）
void initWorld() {
    blockCount = 0;
    // 在赤道上放置一圈草方块
    for (int i = 0; i < 16; i++) {
        float phi = i * 2*PI / 16;
        addBlock(PI/2, phi, SPHERE_RADIUS, BLOCK_GRASS);
    }
    // 随机一些石头和土
    srand(time(NULL));
    for (int i = 0; i < 50; i++) {
        float theta = acosf(2.0f * rand() / RAND_MAX - 1.0f);
        float phi = 2*PI * rand() / RAND_MAX;
        BlockType type = (rand() % 2) ? BLOCK_STONE : BLOCK_DIRT;
        addBlock(theta, phi, SPHERE_RADIUS, type);
    }
    // 北极附近放一个砖块作为标记
    addBlock(0.3f, 0, SPHERE_RADIUS, BLOCK_BRICK);
}

// ====================== 射线投射（检测方块） ======================
// 从玩家位置沿视线方向发射射线，返回最近的方块交点
RaycastResult raycast() {
    RaycastResult res = {0};
    res.blockIndex = -1;

    // 玩家位置和视线方向（世界坐标）
    float px, py, pz;
    sphericalToCartesian(player.theta, player.phi, player.radius, &px, &py, &pz);

    // 计算视线方向：需要将玩家本地方向（yaw/pitch）转换到世界坐标系
    // 简化：我们先计算球面局部坐标系（东、北、天）
    float northX = -sinf(player.theta)*cosf(player.phi);
    float northY = cosf(player.theta);
    float northZ = -sinf(player.theta)*sinf(player.phi);
    float eastX = -sinf(player.phi);
    float eastY = 0;
    float eastZ = cosf(player.phi);
    float upX = px / player.radius;
    float upY = py / player.radius;
    float upZ = pz / player.radius;

    // 根据 yaw/pitch 计算视线
    float yawRad = player.yaw * PI / 180.0f;
    float pitchRad = player.pitch * PI / 180.0f;
    float dirX = cosf(pitchRad) * (cosf(yawRad) * northX + sinf(yawRad) * eastX) + sinf(pitchRad) * upX;
    float dirY = cosf(pitchRad) * (cosf(yawRad) * northY + sinf(yawRad) * eastY) + sinf(pitchRad) * upY;
    float dirZ = cosf(pitchRad) * (cosf(yawRad) * northZ + sinf(yawRad) * eastZ) + sinf(pitchRad) * upZ;

    // 参数化射线：P + t * dir
    float bestT = 100.0f;
    int bestIdx = -1;

    // 首先检测球面本身（如果射线与球面相交）
    float a = dirX*dirX + dirY*dirY + dirZ*dirZ;
    float b = 2.0f * (px*dirX + py*dirY + pz*dirZ);
    float c = px*px + py*py + pz*pz - SPHERE_RADIUS*SPHERE_RADIUS;
    float disc = b*b - 4*a*c;
    if (disc >= 0) {
        float t1 = (-b - sqrtf(disc)) / (2*a);
        float t2 = (-b + sqrtf(disc)) / (2*a);
        float t = (t1 > 0.01f) ? t1 : ((t2 > 0.01f) ? t2 : -1);
        if (t > 0.01f && t < bestT) {
            bestT = t;
            bestIdx = -1; // 球面
        }
    }

    // 检测方块（将每个方块视为一个小立方体附着在球面上，简单起见用球体碰撞检测）
    for (int i = 0; i < blockCount; i++) {
        Block* b = &blocks[i];
        float bx, by, bz;
        sphericalToCartesian(b->theta, b->phi, b->r, &bx, &by, &bz);
        // 方块近似为半径为 BLOCK_SIZE*0.8 的小球体
        float blockRad = BLOCK_SIZE * 0.8f;
        // 解射线与球体交点
        float dx = px - bx;
        float dy = py - by;
        float dz = pz - bz;
        float a2 = dirX*dirX + dirY*dirY + dirZ*dirZ;
        float b2 = 2.0f * (dx*dirX + dy*dirY + dz*dirZ);
        float c2 = dx*dx + dy*dy + dz*dz - blockRad*blockRad;
        float disc2 = b2*b2 - 4*a2*c2;
        if (disc2 >= 0) {
            float t1 = (-b2 - sqrtf(disc2)) / (2*a2);
            float t2 = (-b2 + sqrtf(disc2)) / (2*a2);
            float t = (t1 > 0.01f) ? t1 : ((t2 > 0.01f) ? t2 : -1);
            if (t > 0.01f && t < bestT) {
                bestT = t;
                bestIdx = i;
            }
        }
    }

    if (bestT < 100.0f) {
        res.hit = 1;
        res.blockIndex = bestIdx;
        res.hitX = px + bestT * dirX;
        res.hitY = py + bestT * dirY;
        res.hitZ = pz + bestT * dirZ;
        getNormal(res.hitX, res.hitY, res.hitZ, &res.nx, &res.ny, &res.nz);
    }
    return res;
}

// 在射线击中点放置方块
void placeBlock() {
    RaycastResult res = raycast();
    if (!res.hit) return;

    // 放置位置 = 击中点 + 法线 * BLOCK_SIZE/2
    float placeX = res.hitX + res.nx * BLOCK_SIZE * 0.5f;
    float placeY = res.hitY + res.ny * BLOCK_SIZE * 0.5f;
    float placeZ = res.hitZ + res.nz * BLOCK_SIZE * 0.5f;

    float theta, phi, r;
    cartesianToSpherical(placeX, placeY, placeZ, &theta, &phi, &r);
    // 避免方块重叠太近（简单检查）
    for (int i = 0; i < blockCount; i++) {
        float dist = greatCircleDist(theta, phi, blocks[i].theta, blocks[i].phi);
        if (dist * SPHERE_RADIUS < BLOCK_SIZE) return; // 太近，不放置
    }
    addBlock(theta, phi, SPHERE_RADIUS, BLOCK_BRICK);
}

void breakBlock() {
    RaycastResult res = raycast();
    if (res.hit && res.blockIndex >= 0) {
        removeBlock(res.blockIndex);
    }
}

// ====================== 玩家移动 ======================
void movePlayer(float deltaTime, int forward, int right, int up) {
    float speed = MOVE_SPEED * deltaTime;

    // 计算局部方向（相对于球面切线）
    float northX = -sinf(player.theta)*cosf(player.phi);
    float northY = cosf(player.theta);
    float northZ = -sinf(player.theta)*sinf(player.phi);
    float eastX = -sinf(player.phi);
    float eastY = 0;
    float eastZ = cosf(player.phi);

    // 移动量（在切线平面内）
    float moveTheta = 0, movePhi = 0;
    if (forward) {
        moveTheta += northX * speed;
        movePhi  += northZ * speed;
    }
    if (right) {
        moveTheta += eastX * speed;
        movePhi  += eastZ * speed;
    }

    // 转换到球坐标变化
    float dTheta = (moveTheta * cosf(player.theta) * cosf(player.phi) + movePhi * cosf(player.theta) * sinf(player.phi)) / player.radius;
    float dPhi   = (-moveTheta * sinf(player.phi) + movePhi * cosf(player.phi)) / (player.radius * sinf(player.theta));

    player.theta += dTheta;
    player.phi   += dPhi;

    // 限制 theta 在 (0.1, PI-0.1) 避免极点奇异性
    if (player.theta < 0.1f) player.theta = 0.1f;
    if (player.theta > PI - 0.1f) player.theta = PI - 0.1f;

    // 上下移动改变半径
    player.radius += up * speed;
    if (player.radius < SPHERE_RADIUS + 0.5f) player.radius = SPHERE_RADIUS + 0.5f;
    if (player.radius > SPHERE_RADIUS + 5.0f) player.radius = SPHERE_RADIUS + 5.0f;
}

// ====================== 绘制函数 ======================
void drawBlochSphere() {
    // 半透明球体网格
    glColor4f(0.7f, 0.7f, 0.7f, 0.25f);
    glutWireSphere(SPHERE_RADIUS, 24, 16); // 注意：需要链接 GLUT 或手动实现

    // 坐标轴
    glBegin(GL_LINES);
    glColor3f(1,0.2,0.2); glVertex3f(-SPHERE_RADIUS-0.5,0,0); glVertex3f(SPHERE_RADIUS+0.5,0,0);
    glColor3f(0.2,1,0.2); glVertex3f(0,-SPHERE_RADIUS-0.5,0); glVertex3f(0,SPHERE_RADIUS+0.5,0);
    glColor3f(0.2,0.5,1); glVertex3f(0,0,-SPHERE_RADIUS-0.5); glVertex3f(0,0,SPHERE_RADIUS+0.5);
    glEnd();

    // 极点标签（简单线段表示）
    glPointSize(8.0f);
    glBegin(GL_POINTS);
    glColor3f(1,1,0); glVertex3f(0, SPHERE_RADIUS, 0);
    glColor3f(1,0.5,0); glVertex3f(0, -SPHERE_RADIUS, 0);
    glEnd();
}

void drawBlock(Block* b) {
    float x, y, z;
    sphericalToCartesian(b->theta, b->phi, b->r, &x, &y, &z);

    // 计算局部坐标系：上方向 = 径向向外，前方向 = 沿经线向南？
    float upX = x / b->r;
    float upY = y / b->r;
    float upZ = z / b->r;
    float northX = -sinf(b->theta)*cosf(b->phi);
    float northY = cosf(b->theta);
    float northZ = -sinf(b->theta)*sinf(b->phi);
    float eastX = -sinf(b->phi);
    float eastY = 0;
    float eastZ = cosf(b->phi);

    float r = blockColors[b->type][0];
    float g = blockColors[b->type][1];
    float bl = blockColors[b->type][2];

    glPushMatrix();
    glTranslatef(x, y, z);
    // 旋转使本地Y轴与径向对齐
    // 简化：直接绘制立方体，不旋转，因为方块始终径向朝外看起来更自然？但为了简单，我们直接绘制轴对齐立方体并缩放。
    // 更好的视觉效果：始终面向球心？这里为了省事，绘制一个小球体代替立方体。
    glColor3f(r, g, bl);
    glutSolidSphere(BLOCK_SIZE*0.4f, 6, 6);
    glPopMatrix();
}

void drawAllBlocks() {
    for (int i = 0; i < blockCount; i++) {
        drawBlock(&blocks[i]);
    }
}

void drawPlayerMarker() {
    float px, py, pz;
    sphericalToCartesian(player.theta, player.phi, player.radius, &px, &py, &pz);
    glPushMatrix();
    glTranslatef(px, py, pz);
    glColor3f(1,1,0);
    glutSolidSphere(0.15f, 8, 8);
    glPopMatrix();
}

// ====================== 摄像机设置 ======================
void setupCamera() {
    float px, py, pz;
    sphericalToCartesian(player.theta, player.phi, player.radius, &px, &py, &pz);

    // 计算上方向（径向向外）
    float upX = px / player.radius;
    float upY = py / player.radius;
    float upZ = pz / player.radius;

    // 计算视线方向：基于 yaw/pitch
    float northX = -sinf(player.theta)*cosf(player.phi);
    float northY = cosf(player.theta);
    float northZ = -sinf(player.theta)*sinf(player.phi);
    float eastX = -sinf(player.phi);
    float eastY = 0;
    float eastZ = cosf(player.phi);

    float yawRad = player.yaw * PI / 180.0f;
    float pitchRad = player.pitch * PI / 180.0f;
    float dirX = cosf(pitchRad) * (cosf(yawRad) * northX + sinf(yawRad) * eastX) + sinf(pitchRad) * upX;
    float dirY = cosf(pitchRad) * (cosf(yawRad) * northY + sinf(yawRad) * eastY) + sinf(pitchRad) * upY;
    float dirZ = cosf(pitchRad) * (cosf(yawRad) * northZ + sinf(yawRad) * eastZ) + sinf(pitchRad) * upZ;

    float centerX = px + dirX;
    float centerY = py + dirY;
    float centerZ = pz + dirZ;

    gluLookAt(px, py, pz, centerX, centerY, centerZ, upX, upY, upZ);
}

// ====================== 回调与输入 ======================
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_ESCAPE) {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        if (key == GLFW_KEY_R) {
            player.theta = PI/2;
            player.phi = 0;
            player.radius = SPHERE_RADIUS + 0.5f;
            player.yaw = 0;
            player.pitch = 0;
        }
        if (key == GLFW_KEY_TAB) {
            mouseCaptured = !mouseCaptured;
            glfwSetInputMode(window, GLFW_CURSOR, mouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        }
    }
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (action == GLFW_PRESS) {
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            breakBlock();
        } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            placeBlock();
        }
    }
}

void cursor_pos_callback(GLFWwindow* window, double xpos, double ypos) {
    if (!mouseCaptured) return;
    if (firstMouse) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = 0;
    }
    float xoffset = xpos - lastMouseX;
    float yoffset = lastMouseY - ypos;
    lastMouseX = xpos;
    lastMouseY = ypos;

    xoffset *= MOUSE_SENSITIVITY;
    yoffset *= MOUSE_SENSITIVITY;

    player.yaw += xoffset;
    player.pitch += yoffset;

    if (player.pitch > 89.0f) player.pitch = 89.0f;
    if (player.pitch < -89.0f) player.pitch = -89.0f;
}

// ====================== 主函数 ======================
int main() {
    if (!glfwInit()) return -1;

    GLFWwindow* window = glfwCreateWindow(winWidth, winHeight, "BlochCraft - Minecraft on a Bloch Sphere", NULL, NULL);
    if (!window) { glfwTerminate(); return -1; }

    glfwMakeContextCurrent(window);
    glfwSetKeyCallback(window, key_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetCursorPosCallback(window, cursor_pos_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // 注意：这里使用了 GLUT 的球体绘制函数，因此需要链接 GLUT (-lglut)
    // 如果没有 GLUT，可以用 gluSphere 或自己实现，但为简便，我们依赖 GLUT。
    // 如果不想用 GLUT，可以将 glutWireSphere 替换为 gluSphere(quad, SPHERE_RADIUS, 24, 16) 并设置线框模式。

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);

    initWorld();

    float lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        float currentTime = glfwGetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // 移动输入
        int forward = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
        int backward = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
        int left = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
        int right = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
        int up = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
        int down = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;

        movePlayer(deltaTime, forward - backward, right - left, up - down);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluPerspective(70.0, (double)winWidth / winHeight, 0.1, 100.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        setupCamera();

        drawBlochSphere();
        drawAllBlocks();
        drawPlayerMarker();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    free(blocks);
    glfwTerminate();
    return 0;
}