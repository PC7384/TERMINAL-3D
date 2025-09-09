// terminal_doom.cpp
// Terminal "DOOM"-like raycaster (Wolfenstein-style) in portable C++
// No external libs. Uses ANSI escape codes for Unix; enables VT processing on Windows.
// Controls: W/S forward/back, A/D strafe, Left/Right arrows or Q/E rotate, Esc/X quit.

#include <bits/stdc++.h>
#if defined(_WIN32) || defined(_WIN64)
  #include <conio.h>
  #include <windows.h>
#else
  #include <termios.h>
  #include <unistd.h>
  #include <sys/select.h>
#endif

using namespace std;

// Screen size (characters)
const int SCREEN_W = 120;
const int SCREEN_H = 40;

// Map
const int MAP_W = 24;
const int MAP_H = 24;

const float FOV = 3.14159f / 4.0f * 2.0f; // ~90 degrees

// Player
struct Player {
    float x = 22.0f;
    float y = 12.0f;
    float angle = 3.14159f; // facing left
} player;

// Sample map (24x24) - 1 = wall, 0 = empty
const char worldMap[MAP_H][MAP_W+1] = {
"111111111111111111111111",
"1......................1",
"1..1111.....1111.......1",
"1..............1......11",
"1..1..111.......111....1",
"1..1..............1....1",
"1..1..1111111.....1....1",
"1..1..............1....1",
"1..1..............1....1",
"1..1..............1....1",
"1..111111111......1....1",
"1...........1.....1....1",
"1...........1.....1....1",
"1...........1.....1....1",
"1...........1.....1....1",
"1...........1.....1....1",
"1...11111111.....11....1",
"1......................1",
"1......................1",
"1.....11111............1",
"1......................1",
"1......................1",
"1......................1",
"111111111111111111111111"
};

// Terminal helpers
#if defined(_WIN32) || defined(_WIN64)
void enable_vt_mode() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return;
    DWORD dwMode = 0;
    if (!GetConsoleMode(hOut, &dwMode)) return;
    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
}
bool kbhit_nonblock() { return _kbhit(); }
int getch_nonblock() { if (!_kbhit()) return -1; return _getch(); }
#else
static struct termios orig_term;
void enable_raw_mode() {
    struct termios raw;
    tcgetattr(STDIN_FILENO, &orig_term);
    raw = orig_term;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
}
void disable_raw_mode() {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_term);
}
bool kbhit_nonblock() {
    fd_set set;
    struct timeval tv;
    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    tv.tv_sec = 0; tv.tv_usec = 0;
    return select(STDIN_FILENO + 1, &set, NULL, NULL, &tv) > 0;
}
int getch_nonblock() {
    unsigned char c;
    if (!kbhit_nonblock()) return -1;
    if (read(STDIN_FILENO, &c, 1) <= 0) return -1;
    return c;
}
#endif

inline void clear_screen() { cout << "\x1b[2J\x1b[H"; }
inline void hide_cursor() { cout << "\x1b[?25l"; }
inline void show_cursor() { cout << "\x1b[?25h"; }

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

#if defined(_WIN32) || defined(_WIN64)
    enable_vt_mode();
#else
    enable_raw_mode();
#endif

    hide_cursor();
    clear_screen();

    vector<char> screen(SCREEN_W * SCREEN_H, ' ');

    auto render = [&](void) {
        // buffer -> screen
        cout << "\x1b[H"; // cursor home
        for (int y = 0; y < SCREEN_H; ++y) {
            for (int x = 0; x < SCREEN_W; ++x) {
                cout << screen[y * SCREEN_W + x];
            }
            cout << '\n';
        }
        cout << "Controls: W/S forward/back  A/D strafe  Left/Right or Q/E rotate  Esc/X quit\n";
        cout << "Position: (" << fixed << setprecision(2) << player.x << ", " << player.y << ") Angle: " << player.angle << "\n";
        cout.flush();
    };

    // shading ramp for walls (near -> far)
    const string shades = "█▓▓▒░ .";

    const float moveSpeed = 5.0f;   // units per second
    const float rotSpeed = 3.0f;    // radians per second

    using clock_t = chrono::high_resolution_clock;
    auto tprev = clock_t::now();

    bool running = true;
    while (running) {
        auto tnow = clock_t::now();
        float elapsed = chrono::duration<float>(tnow - tprev).count();
        tprev = tnow;

        // input (non-blocking)
        while (kbhit_nonblock()) {
            int c = getch_nonblock();
            if (c == -1) break;
            // handle escape sequences for arrows on Unix: ESC [ A/B/C/D
            if (c == 27) {
                // try to read next two bytes
                int c2 = getch_nonblock();
                if (c2 == -1) { running = false; break; }
                if (c2 == '[') {
                    int c3 = getch_nonblock();
                    if (c3 == 'A') { // up
                        // forward
                        float nx = player.x + cos(player.angle) * moveSpeed * elapsed;
                        float ny = player.y + sin(player.angle) * moveSpeed * elapsed;
                        if (worldMap[int(ny)][int(nx)] == '.') { player.x = nx; player.y = ny; }
                    } else if (c3 == 'B') { // down
                        float nx = player.x - cos(player.angle) * moveSpeed * elapsed;
                        float ny = player.y - sin(player.angle) * moveSpeed * elapsed;
                        if (worldMap[int(ny)][int(nx)] == '.') { player.x = nx; player.y = ny; }
                    } else if (c3 == 'C') { // right arrow = rotate right
                        player.angle += rotSpeed * elapsed;
                    } else if (c3 == 'D') { // left arrow = rotate left
                        player.angle -= rotSpeed * elapsed;
                    }
                } else {
                    // treat as quit if not arrow sequence
                    running = false; break;
                }
            } else {
                char ch = (char)c;
                if (ch == 'w' || ch == 'W') {
                    float nx = player.x + cos(player.angle) * moveSpeed * elapsed;
                    float ny = player.y + sin(player.angle) * moveSpeed * elapsed;
                    if (worldMap[int(ny)][int(nx)] == '.') { player.x = nx; player.y = ny; }
                } else if (ch == 's' || ch == 'S') {
                    float nx = player.x - cos(player.angle) * moveSpeed * elapsed;
                    float ny = player.y - sin(player.angle) * moveSpeed * elapsed;
                    if (worldMap[int(ny)][int(nx)] == '.') { player.x = nx; player.y = ny; }
                } else if (ch == 'a' || ch == 'A') {
                    // strafe left
                    float nx = player.x + cos(player.angle - 3.14159f/2.0f) * moveSpeed * elapsed;
                    float ny = player.y + sin(player.angle - 3.14159f/2.0f) * moveSpeed * elapsed;
                    if (worldMap[int(ny)][int(nx)] == '.') { player.x = nx; player.y = ny; }
                } else if (ch == 'd' || ch == 'D') {
                    // strafe right
                    float nx = player.x + cos(player.angle + 3.14159f/2.0f) * moveSpeed * elapsed;
                    float ny = player.y + sin(player.angle + 3.14159f/2.0f) * moveSpeed * elapsed;
                    if (worldMap[int(ny)][int(nx)] == '.') { player.x = nx; player.y = ny; }
                } else if (ch == 'q' || ch == 'Q') {
                    player.angle -= rotSpeed * elapsed;
                } else if (ch == 'e' || ch == 'E') {
                    player.angle += rotSpeed * elapsed;
                } else if (ch == 'x' || ch == 'X' || ch == 27) {
                    running = false;
                }
            }
        }

        // clamp angle
        while (player.angle < 0) player.angle += 2.0f * 3.14159f;
        while (player.angle >= 2.0f * 3.14159f) player.angle -= 2.0f * 3.14159f;

        // rendering: raycast column by column
        for (int x = 0; x < SCREEN_W; ++x) {
            // for each column, calculate ray angle
            float rayAngle = (player.angle - FOV/2.0f) + ((float)x / (float)SCREEN_W) * FOV;

            // step size for ray (unit vector)
            float rayDirX = cos(rayAngle);
            float rayDirY = sin(rayAngle);

            float distanceToWall = 0.0f;
            bool hitWall = false;
            bool boundary = false;

            // maximum render distance
            const float MAX_DEPTH = 20.0f;

            // incrementally cast ray
            while (!hitWall && distanceToWall < MAX_DEPTH) {
                distanceToWall += 0.05f;
                int testX = int(player.x + rayDirX * distanceToWall);
                int testY = int(player.y + rayDirY * distanceToWall);

                // outside map = hit
                if (testX < 0 || testX >= MAP_W || testY < 0 || testY >= MAP_H) {
                    hitWall = true;
                    distanceToWall = MAX_DEPTH;
                } else {
                    if (worldMap[testY][testX] != '.') {
                        hitWall = true;

                        // boundary detection (to draw crisp edges) - sample nearby points and see if they are close to wall edges
                        vector<pair<float,float>> p;
                        for (int tx = 0; tx < 2; ++tx)
                            for (int ty = 0; ty < 2; ++ty) {
                                float vx = (float)testX + tx - player.x;
                                float vy = (float)testY + ty - player.y;
                                float d = sqrt(vx*vx + vy*vy);
                                float dot = (rayDirX*vx/d + rayDirY*vy/d);
                                p.emplace_back(d, dot);
                            }
                        sort(p.begin(), p.end(), [](auto &a, auto &b){ return a.first < b.first; });
                        const float BOUNDARY_THRESHOLD = 0.01f;
                        if (acos(p[0].second) < BOUNDARY_THRESHOLD) boundary = true;
                    }
                }
            }

            // calculate ceiling and floor positions
            int ceiling = (float)(SCREEN_H / 2.0) - SCREEN_H / ((float)distanceToWall);
            int floor = SCREEN_H - ceiling;

            // choose wall shade based on distance
            char wallShade;
            if (distanceToWall <= MAX_DEPTH / 4.0f) wallShade = '#';        // very close
            else if (distanceToWall < MAX_DEPTH / 3.0f) wallShade = 'X';
            else if (distanceToWall < MAX_DEPTH / 2.0f) wallShade = 'x';
            else if (distanceToWall < MAX_DEPTH) wallShade = '.';
            else wallShade = ' '; // too far

            if (boundary) wallShade = ' '; // make boundary black for effect

            for (int y = 0; y < SCREEN_H; ++y) {
                if (y <= ceiling) {
                    // ceiling
                    screen[y * SCREEN_W + x] = ' ';
                } else if (y > ceiling && y <= floor) {
                    // wall
                    screen[y * SCREEN_W + x] = wallShade;
                } else {
                    // floor - shade based on distance from center
                    float b = 1.0f - (((float)y - SCREEN_H / 2.0f) / ((float)SCREEN_H / 2.0f));
                    if (b < 0.25f) screen[y * SCREEN_W + x] = '#';
                    else if (b < 0.5f) screen[y * SCREEN_W + x] = 'x';
                    else if (b < 0.75f) screen[y * SCREEN_W + x] = '.';
                    else screen[y * SCREEN_W + x] = ' ';
                }
            }
        }

        render();

        // target approx 60 FPS
        this_thread::sleep_for(chrono::milliseconds(16));
    }

    // cleanup
    show_cursor();
#if !defined(_WIN32) && !defined(_WIN64)
    disable_raw_mode();
#endif
    clear_screen();
    cout << "Bye.\n";
    return 0;
}
