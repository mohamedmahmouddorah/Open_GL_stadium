// pro_stadium_safe.cpp
// PRO Football Stadium - OpenGL + GLUT (no external textures)
// Safe printing: uses sprintf_s on MSVC, snprintf on other compilers.
// Compile (Linux): g++ pro_stadium_safe.cpp -o pro_stadium -lGL -lGLU -lglut -lm
// Compile (Windows MinGW): g++ pro_stadium_safe.cpp -o pro_stadium.exe -lfreeglut -lopengl32 -lglu32 -lm

#include <GL/glut.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// safe sprintf macro
#ifdef _MSC_VER
#define SAFE_SPRINTF(buf, size, fmt, ...) sprintf_s(buf, size, fmt, __VA_ARGS__)
#else
#define SAFE_SPRINTF(buf, size, fmt, ...) snprintf(buf, size, fmt, __VA_ARGS__)
#endif

// Window
int winW = 1200, winH = 700;

// Camera state
float camYaw = 0.0f;       // horizontal rotation (degrees)
float camPitch = 25.0f;    // vertical angle (degrees) - starts looking down from above
float camDistance = 40.0f; // distance from center
int lastMouseX = 0, lastMouseY = 0;
bool mouseDown = false;

// Field dimensions (units)
const float FIELD_LENGTH = 50.0f; // along Z
const float FIELD_WIDTH = 30.0f; // along X

// Ball physics
float ballX = 0.0f, ballY = 0.35f, ballZ = 0.0f;
float ballVelX = 0.0f, ballVelY = 0.0f, ballVelZ = 0.0f;
const float BALL_RADIUS = 0.35f;

// Simple Player structure
struct Player {
    float x, y, z;
    int role;  // 0=GK, 1=Field player
    bool hasBall;
};

// Only 4 players: 2 goalkeepers + 2 field players
const int TOTAL_PLAYERS = 4;
Player players[TOTAL_PLAYERS];

// Ball possession
int ballOwner = 2;  // Start with player 2 (first field player)
float passTimer = 0.0f;
float passDelay = 3.0f;  // Pass every 3 seconds (give time for ball to arrive)
int lastPasser = -1;
float ignoreLastPasserTime = 0.0f;

// Game state
int scoreA = 0, scoreB = 0;
float gameTime = 0.0f;
bool paused = false;

// Cloud animation offset
float cloudOffset = 0.0f;

// Spectator structure
struct Spectator {
    float x, y, z;
    float r, g, b;  // shirt color
};

// Number of spectators (9 benches x 4 people = 36)
const int NUM_SPECTATORS = 36;
Spectator spectators[NUM_SPECTATORS];

// Initialize 4 players
void initPlayers() {
    // Goalkeeper 1 (bottom goal)
    players[0] = { 0.0f, 0.0f, -FIELD_LENGTH / 2 + 2.0f, 0, false };

    // Goalkeeper 2 (top goal)
    players[1] = { 0.0f, 0.0f, FIELD_LENGTH / 2 - 2.0f, 0, false };

    // Field player 1 (blue team - starts with ball)
    players[2] = { -5.0f, 0.0f, -5.0f, 1, true };

    // Field player 2 (red team)
    players[3] = { 5.0f, 0.0f, 5.0f, 1, false };

    // Give ball to player 2
    ballOwner = 2;
    ballX = players[2].x;
    ballZ = players[2].z;
}

// Pass ball between the two field players
void passBall(int from, int to) {
    if (from < 0 || to < 0) return;

    players[from].hasBall = false;
    lastPasser = from;
    ignoreLastPasserTime = 0.35f;

    // Start the kick from the passer position
    ballX = players[from].x;
    ballZ = players[from].z;
    ballY = BALL_RADIUS;

    // Calculate pass velocity
    float dx = players[to].x - ballX;
    float dz = players[to].z - ballZ;
    float dist = sqrtf(dx * dx + dz * dz);

    if (dist > 0.1f) {
        float speed = 8.0f;  // Moderate speed
        ballVelX = (dx / dist) * speed;
        ballVelZ = (dz / dist) * speed;
        ballVelY = 1.0f;  // Gentle low arc
    }

    ballOwner = -1;  // Ball is loose during pass
}

// Helpers
void drawText2D(int x, int y, const char* text) {
    glRasterPos2i(x, y);
    for (const char* c = text; *c; ++c) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
}

// Draw field (green rectangle + white markings)
void drawField() {
    // Grass base
    glColor3f(0.06f, 0.45f, 0.09f);
    glNormal3f(0.0f, 1.0f, 0.0f); // Normal pointing up
    glBegin(GL_QUADS);
    glVertex3f(-FIELD_WIDTH / 2, 0.0f, -FIELD_LENGTH / 2);
    glVertex3f(FIELD_WIDTH / 2, 0.0f, -FIELD_LENGTH / 2);
    glVertex3f(FIELD_WIDTH / 2, 0.0f, FIELD_LENGTH / 2);
    glVertex3f(-FIELD_WIDTH / 2, 0.0f, FIELD_LENGTH / 2);
    glEnd();

    // White lines
    glColor3f(1, 1, 1);
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    // Outer boundary
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-FIELD_WIDTH / 2, 0.01f, -FIELD_LENGTH / 2);
    glVertex3f(FIELD_WIDTH / 2, 0.01f, -FIELD_LENGTH / 2);

    glVertex3f(FIELD_WIDTH / 2, 0.01f, -FIELD_LENGTH / 2);
    glVertex3f(FIELD_WIDTH / 2, 0.01f, FIELD_LENGTH / 2);

    glVertex3f(FIELD_WIDTH / 2, 0.01f, FIELD_LENGTH / 2);
    glVertex3f(-FIELD_WIDTH / 2, 0.01f, FIELD_LENGTH / 2);

    glVertex3f(-FIELD_WIDTH / 2, 0.01f, FIELD_LENGTH / 2);
    glVertex3f(-FIELD_WIDTH / 2, 0.01f, -FIELD_LENGTH / 2);

    // Mid line
    glVertex3f(-FIELD_WIDTH / 2, 0.01f, 0.0f);
    glVertex3f(FIELD_WIDTH / 2, 0.01f, 0.0f);

    // Center circle (approximated with small segments)
    for (int i = 0;i < 360;i += 6) {
        float a1 = (i / 180.0f) * M_PI;
        float a2 = ((i + 6) / 180.0f) * M_PI;
        float r = 4.5f;
        glVertex3f(cos(a1) * r, 0.01f, sin(a1) * r);
        glVertex3f(cos(a2) * r, 0.01f, sin(a2) * r);
    }

    // Penalty boxes (simple rectangles)
    float pbz = FIELD_LENGTH / 2 - 6.0f;
    float pbw = 9.0f;
    // Top box
    glVertex3f(-pbw / 2, 0.01f, FIELD_LENGTH / 2);
    glVertex3f(pbw / 2, 0.01f, FIELD_LENGTH / 2);

    glVertex3f(-pbw / 2, 0.01f, FIELD_LENGTH / 2);
    glVertex3f(-pbw / 2, 0.01f, pbz);

    glVertex3f(pbw / 2, 0.01f, FIELD_LENGTH / 2);
    glVertex3f(pbw / 2, 0.01f, pbz);

    // Bottom box
    glVertex3f(-pbw / 2, 0.01f, -FIELD_LENGTH / 2);
    glVertex3f(pbw / 2, 0.01f, -FIELD_LENGTH / 2);

    glVertex3f(-pbw / 2, 0.01f, -FIELD_LENGTH / 2);
    glVertex3f(-pbw / 2, 0.01f, -pbz);

    glVertex3f(pbw / 2, 0.01f, -FIELD_LENGTH / 2);
    glVertex3f(pbw / 2, 0.01f, -pbz);
    glEnd();

    glLineWidth(1.0f);
}

// Draw goal (3D, simple posts)
void drawGoal(float zpos) {
    glColor3f(1.0f, 1.0f, 1.0f);
    float postH = 2.4f;
    float postX = 3.6f;
    // Left post
    glPushMatrix();
    glTranslatef(-postX / 2, postH / 2, zpos);
    glScalef(0.12f, postH, 0.12f);
    glutSolidCube(1.0);
    glPopMatrix();
    // Right post
    glPushMatrix();
    glTranslatef(postX / 2, postH / 2, zpos);
    glScalef(0.12f, postH, 0.12f);
    glutSolidCube(1.0);
    glPopMatrix();
    // Crossbar
    glPushMatrix();
    glTranslatef(0.0f, postH, zpos);
    glScalef(postX, 0.12f, 0.12f);
    glutSolidCube(1.0);
    glPopMatrix();
}



// Draw Sun with glow effect
void drawSun() {
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);  // Don't apply fog to sun
    glPushMatrix();

    // Sun position in the sky - visible from default camera
    glTranslatef(50.0f, 45.0f, -80.0f);

    // Outer glow (larger, bright)
    glColor3f(1.0f, 0.95f, 0.6f);
    glutSolidSphere(10.0f, 24, 24);

    // Middle glow
    glColor3f(1.0f, 0.9f, 0.4f);
    glutSolidSphere(7.0f, 20, 20);

    // Core sun (bright yellow)
    glColor3f(1.0f, 1.0f, 0.5f);
    glutSolidSphere(5.0f, 24, 24);

    glPopMatrix();
    glEnable(GL_FOG);
    glEnable(GL_LIGHTING);
}

// Draw a single fluffy cloud
void drawCloud(float x, float y, float z, float scale) {
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);  // Don't apply fog to clouds
    glColor3f(1.0f, 1.0f, 1.0f);

    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(scale, scale * 0.5f, scale * 0.6f);

    // Multiple spheres to create fluffy cloud shape
    glutSolidSphere(2.5f, 16, 16);

    glPushMatrix();
    glTranslatef(-2.0f, 0.3f, 0.0f);
    glutSolidSphere(2.0f, 14, 14);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(2.2f, 0.2f, 0.0f);
    glutSolidSphere(2.2f, 14, 14);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.0f, 0.8f, 0.0f);
    glutSolidSphere(1.8f, 12, 12);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(-1.5f, -0.5f, 1.0f);
    glutSolidSphere(1.5f, 12, 12);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(1.5f, -0.3f, -0.8f);
    glutSolidSphere(1.6f, 12, 12);
    glPopMatrix();

    glPopMatrix();
    glEnable(GL_FOG);
    glEnable(GL_LIGHTING);
}

// Draw all clouds with animation
void drawClouds() {
    // Multiple clouds at different positions - more clouds for realism
    drawCloud(-40.0f + cloudOffset, 45.0f, -80.0f, 2.5f);
    drawCloud(20.0f + cloudOffset * 0.7f, 50.0f, -90.0f, 3.0f);
    drawCloud(-15.0f + cloudOffset * 0.5f, 48.0f, -100.0f, 2.0f);
    drawCloud(50.0f + cloudOffset * 0.8f, 42.0f, -70.0f, 2.8f);
    drawCloud(-60.0f + cloudOffset * 0.6f, 55.0f, -95.0f, 2.2f);
    drawCloud(35.0f + cloudOffset * 0.9f, 52.0f, -85.0f, 1.8f);
    drawCloud(-30.0f + cloudOffset * 0.4f, 58.0f, -110.0f, 2.6f);
    // Additional clouds
    drawCloud(70.0f + cloudOffset * 0.3f, 48.0f, -120.0f, 3.2f);
    drawCloud(-80.0f + cloudOffset * 0.65f, 52.0f, -75.0f, 2.3f);
    drawCloud(0.0f + cloudOffset * 0.55f, 60.0f, -130.0f, 2.9f);
    drawCloud(-50.0f + cloudOffset * 0.45f, 44.0f, -65.0f, 2.0f);
    drawCloud(45.0f + cloudOffset * 0.85f, 56.0f, -105.0f, 2.4f);
}

// Draw outdoor bench
void drawBench(float x, float y, float z, float rotation) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(rotation, 0, 1, 0);

    // Bench seat (wooden color)
    glColor3f(0.55f, 0.35f, 0.15f);
    glPushMatrix();
    glTranslatef(0.0f, 0.4f, 0.0f);
    glScalef(3.0f, 0.15f, 0.8f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Bench backrest
    glPushMatrix();
    glTranslatef(0.0f, 0.8f, -0.35f);
    glScalef(3.0f, 0.6f, 0.1f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Legs (metal color)
    glColor3f(0.3f, 0.3f, 0.35f);
    float legPos[4][2] = { {-1.2f, 0.25f}, {1.2f, 0.25f}, {-1.2f, -0.25f}, {1.2f, -0.25f} };
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
        glTranslatef(legPos[i][0], 0.2f, legPos[i][1]);
        glScalef(0.1f, 0.4f, 0.1f);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    glPopMatrix();
}

// Draw a spectator (person sitting) - HORIZONTAL sitting pose facing field
void drawSpectator(float x, float y, float z, float r, float g, float b, float faceAngle) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(faceAngle, 0, 1, 0);  // Rotate to face the field

    // Seated body/Torso (shirt color) - sitting upright
    glColor3f(r, g, b);
    glPushMatrix();
    glTranslatef(0.0f, 0.35f, 0.0f);
    glScalef(0.3f, 0.4f, 0.2f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Head (skin color)
    glColor3f(0.95f, 0.8f, 0.65f);
    glPushMatrix();
    glTranslatef(0.0f, 0.65f, 0.0f);
    glutSolidSphere(0.12f, 10, 10);
    glPopMatrix();

    // Upper legs (thighs - horizontal, sitting on bench)
    glColor3f(0.2f, 0.2f, 0.35f);  // Pants color
    glPushMatrix();
    glTranslatef(-0.08f, 0.12f, 0.15f);
    glScalef(0.1f, 0.1f, 0.3f);  // Horizontal thighs extending forward
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.08f, 0.12f, 0.15f);
    glScalef(0.1f, 0.1f, 0.3f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Lower legs (bent down from bench/knees)
    glPushMatrix();
    glTranslatef(-0.08f, -0.05f, 0.28f);
    glScalef(0.08f, 0.25f, 0.08f);  // Vertical lower legs
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.08f, -0.05f, 0.28f);
    glScalef(0.08f, 0.25f, 0.08f);
    glutSolidCube(1.0);
    glPopMatrix();

    glPopMatrix();
}

// Initialize spectators with random colors - positioned on benches OUTSIDE field
void initSpectators() {
    float colors[][3] = {
        {0.85f, 0.85f, 0.85f},   // Light gray
        {0.2f, 0.4f, 1.0f},   // Blue
        {0.2f, 0.8f, 0.2f},   // Green
        {1.0f, 1.0f, 0.2f},   // Yellow
        {1.0f, 0.5f, 0.0f},   // Orange
        {0.8f, 0.2f, 0.8f},   // Purple
        {1.0f, 1.0f, 1.0f},   // White
        {0.3f, 0.3f, 0.3f}    // Gray
    };

    int idx = 0;

    // Left side bench positions (matching drawOutdoorBenches)
    float leftBenchX = -FIELD_WIDTH / 2 - 4.0f;
    float leftBenchZ[3] = { -10.0f, 0.0f, 10.0f };

    // 4 spectators per bench on left side (3 benches = 12 spectators)
    for (int b = 0; b < 3 && idx < NUM_SPECTATORS; b++) {
        for (int s = 0; s < 4 && idx < NUM_SPECTATORS; s++) {
            spectators[idx].x = leftBenchX;
            spectators[idx].y = 0.4f;  // Bench seat height
            spectators[idx].z = leftBenchZ[b] + (s - 1.5f) * 0.5f;
            int c = (idx * 3) % 8;
            spectators[idx].r = colors[c][0];
            spectators[idx].g = colors[c][1];
            spectators[idx].b = colors[c][2];
            idx++;
        }
    }

    // Right side bench positions (matching drawOutdoorBenches)
    float rightBenchX = FIELD_WIDTH / 2 + 4.0f;
    float rightBenchZ[3] = { -10.0f, 0.0f, 10.0f };

    // 4 spectators per bench on right side (3 benches = 12 spectators)
    for (int b = 0; b < 3 && idx < NUM_SPECTATORS; b++) {
        for (int s = 0; s < 4 && idx < NUM_SPECTATORS; s++) {
            spectators[idx].x = rightBenchX;
            spectators[idx].y = 0.4f;
            spectators[idx].z = rightBenchZ[b] + (s - 1.5f) * 0.5f;
            int c = (idx * 5 + 2) % 8;
            spectators[idx].r = colors[c][0];
            spectators[idx].g = colors[c][1];
            spectators[idx].b = colors[c][2];
            idx++;
        }
    }

    // Back benches positions (matching drawOutdoorBenches)
    float backBenchZ = FIELD_LENGTH / 2 + 5.0f;
    float backBenchX[3] = { -6.0f, 0.0f, 6.0f };

    // 4 spectators per bench on back
    for (int b = 0; b < 3 && idx < NUM_SPECTATORS; b++) {
        for (int s = 0; s < 4 && idx < NUM_SPECTATORS; s++) {
            spectators[idx].x = backBenchX[b] + (s - 1.5f) * 0.5f;
            spectators[idx].y = 0.4f;
            spectators[idx].z = backBenchZ;
            int c = (idx * 7) % 8;
            spectators[idx].r = colors[c][0];
            spectators[idx].g = colors[c][1];
            spectators[idx].b = colors[c][2];
            idx++;
        }
    }
}

// Draw outdoor benches with spectators - OUTSIDE field, properly positioned
void drawOutdoorBenches() {
    // Left side benches (outside field boundary, facing the field)
    float leftBenchX = -FIELD_WIDTH / 2 - 4.0f;
    drawBench(leftBenchX, 0.0f, -10.0f, 90.0f);
    drawBench(leftBenchX, 0.0f, 0.0f, 90.0f);
    drawBench(leftBenchX, 0.0f, 10.0f, 90.0f);

    // Right side benches (outside field boundary, facing the field)
    float rightBenchX = FIELD_WIDTH / 2 + 4.0f;
    drawBench(rightBenchX, 0.0f, -10.0f, -90.0f);
    drawBench(rightBenchX, 0.0f, 0.0f, -90.0f);
    drawBench(rightBenchX, 0.0f, 10.0f, -90.0f);

    // Back area benches (behind top goal, facing toward field)
    float backBenchZ = FIELD_LENGTH / 2 + 5.0f;
    drawBench(-6.0f, 0.0f, backBenchZ, 180.0f);
    drawBench(0.0f, 0.0f, backBenchZ, 180.0f);
    drawBench(6.0f, 0.0f, backBenchZ, 180.0f);

    // Draw spectators with proper facing angles
    for (int i = 0; i < NUM_SPECTATORS; i++) {
        float faceAngle = 0.0f;
        // Left side spectators face right (toward field)
        if (spectators[i].x < -FIELD_WIDTH / 2) {
            faceAngle = 90.0f;
        }
        // Right side spectators face left (toward field)
        else if (spectators[i].x > FIELD_WIDTH / 2) {
            faceAngle = -90.0f;
        }
        // Back spectators face toward center (negative Z)
        else {
            faceAngle = 180.0f;
        }
        drawSpectator(spectators[i].x, spectators[i].y, spectators[i].z,
            spectators[i].r, spectators[i].g, spectators[i].b, faceAngle);
    }
}

// Lamp posts around field
void drawLampPost(float x, float z) {
    glColor3f(0.3f, 0.3f, 0.3f);
    glPushMatrix();
    glTranslatef(x, 4.0f, z);
    glScalef(0.15f, 8.0f, 0.15f);
    glutSolidCube(1.0);
    glPopMatrix();
    glPushMatrix();
    glColor3f(1.0f, 0.95f, 0.6f);
    glTranslatef(x, 7.6f, z);
    glutSolidSphere(0.35f, 10, 10);
    glPopMatrix();
}

// Simple player draw - 4 players only
void drawPlayer(const Player& p, int playerIndex) {
    float r, g, b;
    // Player 0,2 = blue team, Player 1,3 = red team
    if (playerIndex == 0 || playerIndex == 2) {
        r = 0.1f; g = 0.3f; b = 0.9f;  // Blue
    }
    else {
        r = 0.15f; g = 0.75f; b = 0.2f; // Green
    }

    glPushMatrix();
    glTranslatef(p.x, 0.0f, p.z);

    // Legs (shorts color - white)
    glColor3f(1.0f, 1.0f, 1.0f);
    glPushMatrix();
    glTranslatef(-0.12f, 0.35f, 0.0f);
    glScalef(0.15f, 0.7f, 0.15f);
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.12f, 0.35f, 0.0f);
    glScalef(0.15f, 0.7f, 0.15f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Body/Jersey
    glColor3f(r, g, b);
    glPushMatrix();
    glTranslatef(0.0f, 0.95f, 0.0f);
    glScalef(0.45f, 0.6f, 0.25f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Arms
    glPushMatrix();
    glTranslatef(-0.32f, 0.9f, 0.0f);
    glScalef(0.12f, 0.45f, 0.12f);
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.32f, 0.9f, 0.0f);
    glScalef(0.12f, 0.45f, 0.12f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Head
    glColor3f(0.95f, 0.8f, 0.65f);
    glPushMatrix();
    glTranslatef(0.0f, 1.4f, 0.0f);
    glutSolidSphere(0.18f, 12, 12);
    glPopMatrix();

    // Hair
    glColor3f(0.15f, 0.1f, 0.05f);
    glPushMatrix();
    glTranslatef(0.0f, 1.5f, -0.02f);
    glScalef(0.2f, 0.12f, 0.18f);
    glutSolidCube(1.0);
    glPopMatrix();

    // If goalkeeper (player 0 or 1), add gloves
    if (playerIndex == 0 || playerIndex == 1) {
        glColor3f(1.0f, 0.8f, 0.0f);  // Yellow gloves
        glPushMatrix();
        glTranslatef(-0.32f, 0.65f, 0.0f);
        glutSolidSphere(0.1f, 8, 8);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(0.32f, 0.65f, 0.0f);
        glutSolidSphere(0.1f, 8, 8);
        glPopMatrix();
    }

    glPopMatrix();
}

// Draw all 4 players
void drawAllPlayers() {
    for (int i = 0; i < TOTAL_PLAYERS; i++) {
        drawPlayer(players[i], i);
    }
}

// Draw ball with black pentagons pattern
void drawBall() {
    glPushMatrix();
    glTranslatef(ballX, ballY, ballZ);

    // White base
    glColor3f(1.0f, 1.0f, 1.0f);
    glutSolidSphere(BALL_RADIUS, 20, 20);

    // Black patches (simplified)
    glColor3f(0.1f, 0.1f, 0.1f);
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, BALL_RADIUS - 0.02f);
    glutSolidSphere(0.12f, 8, 8);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.0f, BALL_RADIUS - 0.02f, 0.0f);
    glutSolidSphere(0.1f, 8, 8);
    glPopMatrix();

    glPopMatrix();
}

// Ball simulation with player catching
void simulateBall(float dt) {
    // Only simulate physics if ball is loose (no one has it)
    if (ballOwner >= 0) {
        // Ball follows owner
        ballX = players[ballOwner].x;
        ballZ = players[ballOwner].z;
        ballY = BALL_RADIUS;
        ballVelX = ballVelY = ballVelZ = 0;
        return;
    }

    if (ignoreLastPasserTime > 0.0f) {
        ignoreLastPasserTime -= dt;
        if (ignoreLastPasserTime < 0.0f) ignoreLastPasserTime = 0.0f;
    }

    // Gravity on Y
    ballVelY -= 9.8f * dt;
    ballX += ballVelX * dt;
    ballY += ballVelY * dt;
    ballZ += ballVelZ * dt;

    // Ground collision
    if (ballY <= BALL_RADIUS) {
        ballY = BALL_RADIUS;
        ballVelY = -ballVelY * 0.35f;
        ballVelX *= 1.0f;  // NO friction (rolls forever until caught)
        ballVelZ *= 1.0f;
        // removed small velocity stop check to ensure it reaches target
    }

    // Bounds
    float boundX = FIELD_WIDTH; float boundZ = FIELD_LENGTH;
    if (ballX < -boundX) { ballX = -boundX; ballVelX *= -0.5f; }
    if (ballX > boundX) { ballX = boundX; ballVelX *= -0.5f; }
    if (ballZ < -boundZ) { ballZ = -boundZ; ballVelZ *= -0.5f; }
    if (ballZ > boundZ) { ballZ = boundZ; ballVelZ *= -0.5f; }

    // Check if any player catches the ball
    for (int i = 0; i < TOTAL_PLAYERS; i++) {
        if (i == lastPasser && ignoreLastPasserTime > 0.0f) continue;
        float dx = ballX - players[i].x;
        float dz = ballZ - players[i].z;
        float dist = sqrtf(dx * dx + dz * dz);

        // Increased catch radius to ensure players catch the ball
        if (dist < 2.5f && ballY < 2.0f) {
            // Player catches ball
            ballOwner = i;
            players[i].hasBall = true;
            ballVelX = ballVelY = ballVelZ = 0;
            lastPasser = -1;
            ignoreLastPasserTime = 0.0f;
            break;
        }
    }

    // Check goals
    if (ballZ > FIELD_LENGTH / 2.0f + 0.1f) {
        if (fabs(ballX) <= 3.6f / 2.0f + 0.3f) {
            scoreA++;
            ballX = 0; ballZ = 0; ballY = BALL_RADIUS;
            ballVelX = ballVelY = ballVelZ = 0;
            // Reset: give ball to field player 2
            ballOwner = 2;
            players[2].hasBall = true;
        }
    }
    if (ballZ < -FIELD_LENGTH / 2.0f - 0.1f) {
        if (fabs(ballX) <= 3.6f / 2.0f + 0.3f) {
            scoreB++;
            ballX = 0; ballZ = 0; ballY = BALL_RADIUS;
            ballVelX = ballVelY = ballVelZ = 0;
            // Reset: give ball to field player 3
            ballOwner = 3;
            players[3].hasBall = true;
        }
    }
}

// Simple simulation: field players 2 and 3 pass to each other
void simulatePlayers(float dt) {
    // Update pass timer
    passTimer += dt;

    if (ballOwner < 0) return;
    if (passTimer < passDelay) return;

    // Kick/pass logic: player with the ball shoots it to another player
    int target = -1;
    if (ballOwner == 2) target = 3;
    else if (ballOwner == 3) target = 2;
    else if (ballOwner == 0) target = 2;
    else if (ballOwner == 1) target = 3;

    if (target >= 0) {
        passBall(ballOwner, target);
        passTimer = 0.0f;
    }
}

// Draw scoreboard HUD
void drawHUD() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, winW, 0, winH);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glColor3f(1, 1, 1);
    char buf[256];
    SAFE_SPRINTF(buf, sizeof(buf), "Team A %d  -  %d Team B    Time: %.0f s", scoreA, scoreB, gameTime);
    glRasterPos2i(20, winH - 30);
    for (const char* c = buf; *c; ++c) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
    const char* ctl = "Controls: W/A/S/D move camera, Mouse drag rotate, Space = kick, P = pause";
    glRasterPos2i(20, 20);
    for (const char* c = ctl; *c; ++c) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *c);
    glEnable(GL_LIGHTING);
    glPopMatrix();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

// Main display
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // compute camera position in spherical coordinates
    float yaw = camYaw * (M_PI / 180.0f);
    float pitch = camPitch * (M_PI / 180.0f);
    float cx = camDistance * cosf(pitch) * sinf(yaw);
    float cy = camDistance * sinf(pitch);
    float cz = camDistance * cosf(pitch) * cosf(yaw);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(cx, cy, cz, 0.0, 0.8, 0.0, 0.0, 1.0, 0.0);

    // Draw sky elements (sun and clouds) first
    drawSun();
    drawClouds();

    // Simple single light source (sun)
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    GLfloat lightpos[] = { 50.0f, 80.0f, -30.0f, 1.0f };
    GLfloat ambient[] = { 0.4f, 0.4f, 0.4f, 1.0f };
    GLfloat diffuse[] = { 0.8f, 0.8f, 0.75f, 1.0f };
    GLfloat specular[] = { 0.3f, 0.3f, 0.3f, 1.0f };  // Reduced specular
    glLightfv(GL_LIGHT0, GL_POSITION, lightpos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, specular);

    // Disable secondary light
    glDisable(GL_LIGHT1);

    // Ground plane (slightly below field) - improved grass color outside field
    glDisable(GL_LIGHTING);
    glColor3f(0.08f, 0.35f, 0.08f);  // Darker grass around field
    glNormal3f(0.0f, 1.0f, 0.0f);    // Normal pointing up
    glBegin(GL_QUADS);
    glVertex3f(-FIELD_WIDTH * 2, -0.01f, -FIELD_LENGTH * 2);
    glVertex3f(FIELD_WIDTH * 2, -0.01f, -FIELD_LENGTH * 2);
    glVertex3f(FIELD_WIDTH * 2, -0.01f, FIELD_LENGTH * 2);
    glVertex3f(-FIELD_WIDTH * 2, -0.01f, FIELD_LENGTH * 2);
    glEnd();
    glEnable(GL_LIGHTING);

    // Field and objects
    drawField();

    drawGoal(FIELD_LENGTH / 2.0f + 0.001f);
    drawGoal(-FIELD_LENGTH / 2.0f - 0.001f);



    // Draw outdoor benches and spectators
    drawOutdoorBenches();

    drawLampPost(-FIELD_WIDTH / 2.0f - 3.0f, -FIELD_LENGTH / 2.0f + 6.0f);
    drawLampPost(FIELD_WIDTH / 2.0f + 3.0f, -FIELD_LENGTH / 2.0f + 6.0f);
    drawLampPost(-FIELD_WIDTH / 2.0f - 3.0f, FIELD_LENGTH / 2.0f - 6.0f);
    drawLampPost(FIELD_WIDTH / 2.0f + 3.0f, FIELD_LENGTH / 2.0f - 6.0f);

    // All Players (22 total)
    drawAllPlayers();

    // Ball
    drawBall();

    // HUD overlay
    drawHUD();

    glutSwapBuffers();
}

// Idle / timer
void updateTimer(int v) {
    if (!paused) {
        float dt = 0.016f; // ~60fps
        gameTime += dt;

        // simulate simple physics
        simulatePlayers(dt);
        simulateBall(dt);

        // Animate clouds - slow drift
        cloudOffset += dt * 0.5f;
        if (cloudOffset > 100.0f) cloudOffset = -100.0f;
    }
    glutPostRedisplay();
    glutTimerFunc(16, updateTimer, 0);
}

// Controls
void keyboard(unsigned char key, int x, int y) {
    (void)x; (void)y;
    if (key == 27) exit(0);
    if (key == 'p' || key == 'P') paused = !paused;
    if (key == ' ') {
        // If a player currently owns the ball, release it first
        if (ballOwner >= 0) {
            players[ballOwner].hasBall = false;
            lastPasser = ballOwner;
            ignoreLastPasserTime = 0.35f;
            ballOwner = -1;
        }
        // kick ball from camera direction: set velocity forward
        // compute forward vector from camera yaw/pitch
        float yaw = camYaw * (M_PI / 180.0f);
        float pitch = camPitch * (M_PI / 180.0f);
        float fx = sinf(yaw) * cosf(pitch);
        float fy = sinf(pitch);
        float fz = cosf(yaw) * cosf(pitch);
        // apply impulse
        ballVelX += fx * 12.0f;
        ballVelY += fabsf(fy) * 3.5f + 1.5f;
        ballVelZ += fz * 12.0f;
    }
    if (key == 'w' || key == 'W') { camDistance -= 2.0f; if (camDistance < 6) camDistance = 6; }
    if (key == 's' || key == 'S') { camDistance += 2.0f; if (camDistance > 200) camDistance = 200; }
    glutPostRedisplay();
}

void specialKeys(int k, int x, int y) {
    (void)x; (void)y;
    if (k == GLUT_KEY_LEFT) camYaw -= 6.0f;
    if (k == GLUT_KEY_RIGHT) camYaw += 6.0f;
    if (k == GLUT_KEY_UP) camPitch += 4.0f;
    if (k == GLUT_KEY_DOWN) camPitch -= 4.0f;
    // Limit pitch: only view from ABOVE the field (positive pitch = looking down from above)
    if (camPitch > 89) camPitch = 89;
    if (camPitch < 5) camPitch = 5;  // Keep camera above field, minimum 5 degrees up
    glutPostRedisplay();
}

// Mouse drag to rotate camera
void mouseButton(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) { mouseDown = true; lastMouseX = x; lastMouseY = y; }
        else mouseDown = false;
    }
    // mouse wheel (some GLUT send 3/4)
    if (button == 3) { camDistance -= 2.0f; if (camDistance < 6) camDistance = 6; }
    if (button == 4) { camDistance += 2.0f; if (camDistance > 200) camDistance = 200; }
}

void mouseMotion(int x, int y) {
    if (!mouseDown) return;
    int dx = x - lastMouseX;
    int dy = y - lastMouseY;
    camYaw += dx * 0.3f;
    camPitch -= dy * 0.25f;
    // Limit pitch: only view from ABOVE the field
    if (camPitch > 89) camPitch = 89;
    if (camPitch < 5) camPitch = 5;  // Keep camera above field, minimum 5 degrees up
    lastMouseX = x; lastMouseY = y;
    glutPostRedisplay();
}

// Initialize GL
void initGL() {
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);

    // material defaults - improved for realism
    GLfloat mat_spec[] = { 0.4f, 0.4f, 0.4f, 1.0f };
    glMaterialfv(GL_FRONT, GL_SPECULAR, mat_spec);
    glMaterialf(GL_FRONT, GL_SHININESS, 32.0f);

    // Enable fog for depth/atmosphere (optional realism)
    glEnable(GL_FOG);
    GLfloat fogColor[] = { 0.55f, 0.75f, 0.95f, 1.0f };
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_DENSITY, 0.003f);
    glFogf(GL_FOG_START, 50.0f);
    glFogf(GL_FOG_END, 300.0f);
    glFogi(GL_FOG_MODE, GL_LINEAR);

    // background sky color - nice blue gradient
    glClearColor(0.55f, 0.75f, 0.95f, 1.0f);

    // Initialize 4 players
    initPlayers();

    // Initialize spectators
    initSpectators();
}

// Reshape
void reshape(int w, int h) {
    if (h == 0) h = 1;
    winW = w; winH = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, (double)w / (double)h, 0.1, 1000.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

// Entry
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(winW, winH);
    glutCreateWindow("PRO Football Stadium - OpenGL (Safe sprintf)");

    initGL();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseMotion);
    glutTimerFunc(16, updateTimer, 0);

    glutMainLoop();
    return 0;
}
