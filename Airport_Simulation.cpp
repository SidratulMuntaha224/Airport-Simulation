/*
    AIRPORT SIMULATION - DAY AND NIGHT FLIGHT SYSTEM
    Student: Sidratul Muntaha Orni
    ID: 242311164
    Section: E

    IDE: Code::Blocks
    Language: C++
    Graphics library: OpenGL + GLUT / FreeGLUT

    Controls:
      SPACE : Pause / resume animation
      + / = : Increase animation speed
      -     : Decrease animation speed
      R     : Reflect the moving aircraft horizontally (Lab 8)
      H     : Toggle horizontal shearing on the moving aircraft (Lab 8)
      Arrow keys: Move the small parked aircraft on the apron
      ESC   : Exit

    One complete day/night cycle takes about 60 seconds at normal speed.
    Four flights occur in each cycle: two takeoffs and two landings.
*/

#include <GL/glut.h>
#include <cmath>
#include <cstdlib>

const float PI = 3.14159265f;
const int WINDOW_W = 1000;
const int WINDOW_H = 600;

bool paused = false;
bool reflectPlane = false;
bool shearPlane = false;
float animationSpeed = 1.0f;
float manualX = 0.0f;
float manualY = 0.0f;
float cycleTime = 0.0f;
int previousTime = 0;

// ------------------------------------------------------------
// Basic helpers
// ------------------------------------------------------------
float clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

float mixf(float a, float b, float t) {
    return a + (b - a) * t;
}

void setColor(float r, float g, float b) {
    glColor3f(r, g, b);
}

void filledRect(float x1, float y1, float x2, float y2,
                float r, float g, float b) {
    setColor(r, g, b);
    glBegin(GL_QUADS);
    glVertex2f(x1, y1); glVertex2f(x2, y1);
    glVertex2f(x2, y2); glVertex2f(x1, y2);
    glEnd();
}

void polygon(const float pts[][2], int n, float r, float g, float b) {
    setColor(r, g, b);
    glBegin(GL_POLYGON);
    for (int i = 0; i < n; ++i) glVertex2f(pts[i][0], pts[i][1]);
    glEnd();
}

void drawText(float x, float y, const char* text, void* font = GLUT_BITMAP_HELVETICA_18) {
    setColor(1.0f, 1.0f, 1.0f);
    glRasterPos2f(x, y);
    for (const char* p = text; *p; ++p) glutBitmapCharacter(font, *p);
}

// ------------------------------------------------------------
// Lab 3 and Lab 4: DDA line drawing algorithm
// ------------------------------------------------------------
void drawDDALine(int x1, int y1, int x2, int y2) {
    int dx = x2 - x1;
    int dy = y2 - y1;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (steps == 0) {
        glBegin(GL_POINTS); glVertex2i(x1, y1); glEnd();
        return;
    }
    float xInc = (float)dx / steps;
    float yInc = (float)dy / steps;
    float x = (float)x1, y = (float)y1;
    glBegin(GL_POINTS);
    for (int i = 0; i <= steps; ++i) {
        glVertex2i((int)round(x), (int)round(y));
        x += xInc;
        y += yInc;
    }
    glEnd();
}

// ------------------------------------------------------------
// Lab 6 and Lab 7: Bresenham line drawing algorithm
// Handles all line slopes.
// ------------------------------------------------------------
void drawBresenhamLine(int x1, int y1, int x2, int y2) {
    int dx = abs(x2 - x1), sx = (x1 < x2) ? 1 : -1;
    int dy = -abs(y2 - y1), sy = (y1 < y2) ? 1 : -1;
    int error = dx + dy;
    glBegin(GL_POINTS);
    while (true) {
        glVertex2i(x1, y1);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * error;
        if (e2 >= dy) { error += dy; x1 += sx; }
        if (e2 <= dx) { error += dx; y1 += sy; }
    }
    glEnd();
}

// ------------------------------------------------------------
// Lab 5: Midpoint circle drawing algorithm
// ------------------------------------------------------------
void plotCirclePoints(int cx, int cy, int x, int y) {
    glVertex2i(cx + x, cy + y); glVertex2i(cx - x, cy + y);
    glVertex2i(cx + x, cy - y); glVertex2i(cx - x, cy - y);
    glVertex2i(cx + y, cy + x); glVertex2i(cx - y, cy + x);
    glVertex2i(cx + y, cy - x); glVertex2i(cx - y, cy - x);
}

void drawMidpointCircle(int cx, int cy, int radius) {
    int x = 0, y = radius;
    int p = 1 - radius;
    glBegin(GL_POINTS);
    while (x <= y) {
        plotCirclePoints(cx, cy, x, y);
        ++x;
        if (p < 0) p += 2 * x + 1;
        else { --y; p += 2 * (x - y) + 1; }
    }
    glEnd();
}

// Filled circles are made from triangle fans; the midpoint outline is
// also drawn to demonstrate the lab algorithm.
void drawFilledCircle(float cx, float cy, float radius,
                      float r, float g, float b) {
    setColor(r, g, b);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= 100; ++i) {
        float a = 2.0f * PI * i / 100.0f;
        glVertex2f(cx + cos(a) * radius, cy + sin(a) * radius);
    }
    glEnd();
    setColor(r * 0.75f, g * 0.75f, b * 0.75f);
    glPointSize(2.0f);
    drawMidpointCircle((int)cx, (int)cy, (int)radius);
    glPointSize(1.0f);
}

// ------------------------------------------------------------
// Sky, sun and moon: day/night cycle
// ------------------------------------------------------------
void drawSky(float t) {
    // t = 0..1. First half is daytime; second half is nighttime.
    float daylight = 0.5f + 0.5f * cos(2.0f * PI * t);
    daylight = clamp01(daylight);
    float topR = mixf(0.025f, 0.18f, daylight);
    float topG = mixf(0.035f, 0.55f, daylight);
    float topB = mixf(0.13f, 0.92f, daylight);
    float lowR = mixf(0.04f, 0.72f, daylight);
    float lowG = mixf(0.06f, 0.82f, daylight);
    float lowB = mixf(0.18f, 0.98f, daylight);

    glBegin(GL_QUADS);
    glColor3f(lowR, lowG, lowB); glVertex2f(0, 180); glVertex2f(1000, 180);
    glColor3f(topR, topG, topB); glVertex2f(1000, 600); glVertex2f(0, 600);
    glEnd();

    // Stars become visible at night.
    if (daylight < 0.35f) {
        float visibility = (0.35f - daylight) / 0.35f;
        setColor(visibility, visibility, visibility);
        for (int i = 0; i < 45; ++i) {
            int x = (i * 173 + 37) % 980 + 10;
            int y = 260 + (i * 97) % 320;
            glPointSize((i % 4 == 0) ? 3.0f : 2.0f);
            glBegin(GL_POINTS); glVertex2i(x, y); glEnd();
        }
        glPointSize(1.0f);
    }

    if (t < 0.5f) {
        // Sun rises from left, reaches the top, and sets on the right.
        float p = t / 0.5f;
        float x = 70.0f + 860.0f * p;
        float y = 245.0f + 245.0f * sin(PI * p);
        drawFilledCircle(x, y, 31, 1.0f, 0.78f, 0.12f);
    } else {
        // Moon follows a similar arc during nighttime.
        float p = (t - 0.5f) / 0.5f;
        float x = 70.0f + 860.0f * p;
        float y = 245.0f + 245.0f * sin(PI * p);
        drawFilledCircle(x, y, 27, 0.88f, 0.91f, 1.0f);
        drawFilledCircle(x + 12, y + 8, 25, 0.035f, 0.055f, 0.16f);
    }
}

// ------------------------------------------------------------
// Airport environment: ground, terminal, tower and runway
// ------------------------------------------------------------
void drawAirport(float t) {
    float daylight = 0.5f + 0.5f * cos(2.0f * PI * t);
    float ground = mixf(0.12f, 0.24f, daylight);

    // Grass and distant horizon.
    filledRect(0, 0, 1000, 185, ground * 0.55f, ground, ground * 0.48f);
    filledRect(0, 170, 1000, 185, 0.34f, 0.36f, 0.35f);

    // Terminal building.
    filledRect(75, 190, 410, 330, 0.68f, 0.72f, 0.76f);
    filledRect(65, 325, 420, 345, 0.35f, 0.39f, 0.44f);
    filledRect(90, 205, 395, 315, 0.18f, 0.30f, 0.39f);
    // Glass panels.
    for (int x = 102; x < 390; x += 42) {
        filledRect((float)x, 218, (float)x + 28, 302, 0.30f, 0.62f, 0.78f);
        drawBresenhamLine(x + 30, 215, x + 30, 305);
    }
    filledRect(185, 190, 285, 235, 0.72f, 0.74f, 0.76f);
    filledRect(205, 190, 265, 226, 0.15f, 0.22f, 0.29f);

    // Control tower.
    filledRect(465, 190, 505, 370, 0.72f, 0.74f, 0.76f);
    filledRect(445, 355, 525, 395, 0.25f, 0.34f, 0.43f);
    filledRect(450, 365, 520, 390, 0.20f, 0.62f, 0.80f);
    filledRect(438, 395, 532, 405, 0.38f, 0.40f, 0.43f);
    drawBresenhamLine(485, 405, 485, 435);
    drawBresenhamLine(470, 435, 500, 435);

    // Airport sign.
    filledRect(555, 275, 690, 325, 0.08f, 0.22f, 0.17f);
    setColor(0.95f, 0.92f, 0.70f);
    drawText(575, 295, "INTERNATIONAL AIRPORT", GLUT_BITMAP_HELVETICA_12);

    // Apron and runway.
    filledRect(0, 0, 1000, 85, 0.19f, 0.20f, 0.22f);
    filledRect(0, 85, 1000, 95, 0.36f, 0.37f, 0.38f);
    // Runway edge lines and centre dashed markings (DDA/Bresenham).
    setColor(0.94f, 0.94f, 0.88f);
    glLineWidth(3.0f);
    drawDDALine(15, 18, 985, 18);
    drawDDALine(15, 75, 985, 75);
    glLineWidth(1.0f);
    for (int x = 35; x < 970; x += 95) {
        setColor(0.95f, 0.95f, 0.90f);
        glBegin(GL_LINES);
        glVertex2f((float)x, 46); glVertex2f((float)x + 48, 46);
        glEnd();
    }

    // Runway lights: more visible at night.
    float light = (1.0f - daylight) * 0.9f + 0.15f;
    for (int x = 20; x <= 980; x += 40) {
        drawFilledCircle((float)x, 15, 3.0f, 0.8f * light, 0.9f * light, light);
        drawFilledCircle((float)x, 78, 3.0f, 0.8f * light, 0.9f * light, light);
    }

    // Apron parking bay markings.
    setColor(0.78f, 0.80f, 0.78f);
    for (int x = 110; x <= 870; x += 150) {
        drawDDALine(x, 105, x + 65, 170);
        drawDDALine(x + 65, 170, x + 125, 105);
    }

    // Tower beacon blinks.
    int blink = (glutGet(GLUT_ELAPSED_TIME) / 450) % 2;
    drawFilledCircle(485, 440, 5, blink ? 1.0f : 0.25f, 0.05f, 0.05f);
}

// ------------------------------------------------------------
// Airplane model: composite object built from polygons/lines.
// ------------------------------------------------------------
void drawAirplaneShape() {
    // Fuselage.
    const float body[][2] = {
        {-65, -7}, {-48, -12}, {43, -10}, {65, 0},
        {43, 10}, {-48, 12}, {-65, 7}
    };
    polygon(body, 7, 0.88f, 0.90f, 0.94f);

    // Main wings.
    const float wing[][2] = {
        {-8, -4}, {18, -4}, {48, -48}, {30, -50}, {-22, -8}
    };
    polygon(wing, 5, 0.18f, 0.38f, 0.72f);
    const float upperWing[][2] = {
        {-8, 4}, {18, 4}, {48, 48}, {30, 50}, {-22, 8}
    };
    polygon(upperWing, 5, 0.18f, 0.38f, 0.72f);

    // Tail.
    const float tail[][2] = {{-48, 5}, {-35, 5}, {-52, 29}, {-62, 28}};
    polygon(tail, 4, 0.15f, 0.30f, 0.58f);
    const float tail2[][2] = {{-48, -5}, {-35, -5}, {-52, -29}, {-62, -28}};
    polygon(tail2, 4, 0.15f, 0.30f, 0.58f);

    // Cockpit and windows.
    filledRect(43, 1, 54, 7, 0.10f, 0.25f, 0.38f);
    for (int x = -35; x <= 25; x += 15)
        drawFilledCircle((float)x, 5, 2.2f, 0.12f, 0.28f, 0.42f);

    // Navigation lights blink.
    int blink = (glutGet(GLUT_ELAPSED_TIME) / 220) % 2;
    drawFilledCircle(34, 42, 4, blink ? 1.0f : 0.18f, 0.08f, 0.08f);
    drawFilledCircle(34, -42, 4, 0.08f, blink ? 1.0f : 0.15f, 0.08f);
    drawFilledCircle(-58, 0, 3, 1.0f, 0.85f, 0.25f);
}

void drawAirplane(float x, float y, float angle, float scale) {
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glRotatef(angle, 0.0f, 0.0f, 1.0f);
    float sx = reflectPlane ? -scale : scale;
    glScalef(sx, scale, 1.0f); // Lab 9: scaling transformation
    if (shearPlane) {
        // Lab 8: horizontal shearing transformation.
        const GLfloat shearMatrix[16] = {
            1, 0, 0, 0,
            0.35f, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1
        };
        glMultMatrixf(shearMatrix);
    }
    drawAirplaneShape();
    glPopMatrix();
}

// ------------------------------------------------------------
// Flight scheduler: four events in each 60-second cycle.
// Each event lasts 7.2 seconds (12% of a cycle).
// ------------------------------------------------------------
void drawScheduledFlights(float t) {
    const float starts[4] = {0.08f, 0.30f, 0.58f, 0.80f};
    for (int i = 0; i < 4; ++i) {
        float p = (t - starts[i]) / 0.12f;
        if (p >= 0.0f && p <= 1.0f) {
            float x = 90.0f + 820.0f * p;
            float y, angle;
            bool takeoff = (i == 0 || i == 2);
            if (takeoff) {
                y = 110.0f + 245.0f * p * p;
                angle = 18.0f * p;
            } else {
                y = 355.0f - 245.0f * p * p;
                angle = -16.0f * (1.0f - p);
            }
            drawAirplane(x, y, angle, 0.85f);
        }
    }
}

// A second small aircraft can be moved with the arrow keys.
void drawParkedAircraft() {
    drawAirplane(760.0f + manualX, 135.0f + manualY, 0.0f, 0.48f);
}

// ------------------------------------------------------------
// HUD and display
// ------------------------------------------------------------
void drawHUD(float t) {
    float daylight = 0.5f + 0.5f * cos(2.0f * PI * t);
    setColor(1.0f, 1.0f, 1.0f);
    drawText(20, 565, "VARRENDRA AIRPORT - DAY & NIGHT FLIGHT SIMULATION");
    drawText(20, 540, paused ? "STATUS: PAUSED" : "STATUS: LIVE");
    drawText(20, 515, daylight > 0.5f ? "SCENE: DAYTIME" : "SCENE: NIGHTTIME");
    drawText(20, 490, "SPACE: Pause   +/-: Speed   R: Reflect   H: Shear   Arrows: Move apron plane");
    drawText(20, 465, "Flights per cycle: 2 takeoffs + 2 landings | Cycle: about 60 seconds");
}

void display() {
    float t = cycleTime - floor(cycleTime);
    glClear(GL_COLOR_BUFFER_BIT);

    drawSky(t);
    drawAirport(t);
    drawScheduledFlights(t);
    drawParkedAircraft();
    drawHUD(t);

    glutSwapBuffers();
}

// ------------------------------------------------------------
// Animation timer: time delay / continuous transformation (Lab 9)
// ------------------------------------------------------------
void update(int value) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    if (previousTime == 0) previousTime = now;
    int delta = now - previousTime;
    previousTime = now;

    if (!paused) {
        cycleTime += (delta / 60000.0f) * animationSpeed;
    }
    glutPostRedisplay();
    glutTimerFunc(16, update, 0);
}

// ------------------------------------------------------------
// Keyboard controls (Lab 10)
// ------------------------------------------------------------
void keyboard(unsigned char key, int x, int y) {
    switch (key) {
        case 27: exit(0); break;
        case ' ': paused = !paused; break;
        case '+':
        case '=': animationSpeed += 0.25f; if (animationSpeed > 3.0f) animationSpeed = 3.0f; break;
        case '-': animationSpeed -= 0.25f; if (animationSpeed < 0.25f) animationSpeed = 0.25f; break;
        case 'r':
        case 'R': reflectPlane = !reflectPlane; break;
        case 'h':
        case 'H': shearPlane = !shearPlane; break;
    }
    glutPostRedisplay();
}

void specialKeys(int key, int x, int y) {
    const float step = 10.0f;
    if (key == GLUT_KEY_LEFT) manualX -= step;
    if (key == GLUT_KEY_RIGHT) manualX += step;
    if (key == GLUT_KEY_UP) manualY += step;
    if (key == GLUT_KEY_DOWN) manualY -= step;

    if (manualX < -650) manualX = -650;
    if (manualX > 220) manualX = 220;
    if (manualY < -80) manualY = -80;
    if (manualY > 230) manualY = 230;
    glutPostRedisplay();
}

// ------------------------------------------------------------
// OpenGL / GLUT initialization (Lab 1)
// ------------------------------------------------------------
void init() {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0.0, 1000.0, 0.0, 600.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glPointSize(2.0f);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutInitWindowPosition(100, 50);
    glutCreateWindow("Airport Simulation - Sidratul Muntaha Orni");

    init();
    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutTimerFunc(16, update, 0);

    glutMainLoop();
    return 0;
}
