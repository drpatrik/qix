#include <SDL.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <queue>
#include <cstdlib>
#include <ctime>

const int SCREEN_WIDTH = 800;
const int SCREEN_HEIGHT = 600;
const int PLAYER_SPEED = 3;

struct Point {
    float x, y;
    bool operator==(const Point& other) const {
        return (int)x == (int)other.x && (int)y == (int)other.y;
    }
};

struct Qix {
    std::vector<Point> segments;
    std::vector<Point> velocities;
    const int NUM_SEGMENTS = 8;

    Qix() {
        // Initialize Qix in the center with random positions
        for (int i = 0; i < NUM_SEGMENTS; i++) {
            segments.push_back({
                SCREEN_WIDTH/2.0f + (rand() % 100 - 50),
                SCREEN_HEIGHT/2.0f + (rand() % 100 - 50)
            });
            velocities.push_back({
                (rand() % 200 - 100) / 50.0f,
                (rand() % 200 - 100) / 50.0f
            });
        }
    }

    void update() {
        // Move each segment independently
        for (size_t i = 0; i < segments.size(); i++) {
            segments[i].x += velocities[i].x;
            segments[i].y += velocities[i].y;

            // Randomly change velocity occasionally
            if (rand() % 20 == 0) {
                velocities[i].x += (rand() % 100 - 50) / 100.0f;
                velocities[i].y += (rand() % 100 - 50) / 100.0f;

                // Clamp velocities
                velocities[i].x = std::max(-3.0f, std::min(3.0f, velocities[i].x));
                velocities[i].y = std::max(-3.0f, std::min(3.0f, velocities[i].y));
            }

            // Keep within bounds (with margin)
            if (segments[i].x < 50 || segments[i].x > SCREEN_WIDTH - 50) {
                velocities[i].x = -velocities[i].x;
                segments[i].x = std::max(50.0f, std::min((float)SCREEN_WIDTH - 50, segments[i].x));
            }
            if (segments[i].y < 50 || segments[i].y > SCREEN_HEIGHT - 50) {
                velocities[i].y = -velocities[i].y;
                segments[i].y = std::max(50.0f, std::min((float)SCREEN_HEIGHT - 50, segments[i].y));
            }
        }

        // Apply some cohesion - segments attract to their neighbors
        std::vector<Point> adjustments(segments.size(), {0, 0});
        for (size_t i = 0; i < segments.size(); i++) {
            size_t next = (i + 1) % segments.size();
            float dx = segments[next].x - segments[i].x;
            float dy = segments[next].y - segments[i].y;
            float dist = sqrt(dx*dx + dy*dy);

            if (dist > 80) { // Too far apart, pull together
                adjustments[i].x += dx * 0.02f;
                adjustments[i].y += dy * 0.02f;
            } else if (dist < 20) { // Too close, push apart
                adjustments[i].x -= dx * 0.02f;
                adjustments[i].y -= dy * 0.02f;
            }
        }

        for (size_t i = 0; i < segments.size(); i++) {
            segments[i].x += adjustments[i].x;
            segments[i].y += adjustments[i].y;
        }
    }
};

class QixGame {
private:
    SDL_Window* window;
    SDL_Renderer* renderer;
    bool running;

    Point player;
    std::vector<Point> currentLine;
    std::vector<std::vector<bool>> claimed;
    std::vector<std::vector<bool>> border;
    Qix qix;

    int lives;
    float percentClaimed;
    bool drawing;

public:
    QixGame() : window(nullptr), renderer(nullptr), running(true),
                lives(3), percentClaimed(0), drawing(false) {
        srand(time(nullptr));
        claimed.resize(SCREEN_WIDTH, std::vector<bool>(SCREEN_HEIGHT, false));
        border.resize(SCREEN_WIDTH, std::vector<bool>(SCREEN_HEIGHT, false));

        // Initialize border
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            border[x][0] = border[x][SCREEN_HEIGHT-1] = true;
            claimed[x][0] = claimed[x][SCREEN_HEIGHT-1] = true;
        }
        for (int y = 0; y < SCREEN_HEIGHT; y++) {
            border[0][y] = border[SCREEN_WIDTH-1][y] = true;
            claimed[0][y] = claimed[SCREEN_WIDTH-1][y] = true;
        }

        player = {0, SCREEN_HEIGHT/2.0f};
    }

    bool init() {
        if (SDL_Init(SDL_INIT_VIDEO) < 0) return false;

        window = SDL_CreateWindow("Qix Clone",
                                   SDL_WINDOWPOS_CENTERED,
                                   SDL_WINDOWPOS_CENTERED,
                                   SCREEN_WIDTH, SCREEN_HEIGHT,
                                   SDL_WINDOW_SHOWN);
        if (!window) return false;

        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
        if (!renderer) return false;

        return true;
    }

    void handleInput() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
            }
        }

        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        Point newPos = player;

        if (keys[SDL_SCANCODE_UP]) newPos.y -= PLAYER_SPEED;
        if (keys[SDL_SCANCODE_DOWN]) newPos.y += PLAYER_SPEED;
        if (keys[SDL_SCANCODE_LEFT]) newPos.x -= PLAYER_SPEED;
        if (keys[SDL_SCANCODE_RIGHT]) newPos.x += PLAYER_SPEED;

        // Check bounds
        newPos.x = std::max(0.0f, std::min((float)SCREEN_WIDTH-1, newPos.x));
        newPos.y = std::max(0.0f, std::min((float)SCREEN_HEIGHT-1, newPos.y));

        int ix = (int)newPos.x, iy = (int)newPos.y;

        // Check if on border or claimed area
        bool onSafe = border[ix][iy] || claimed[ix][iy];

        if (!drawing && !onSafe) {
            // Started drawing
            drawing = true;
            currentLine.clear();
            currentLine.push_back(player);
        } else if (drawing && onSafe) {
            // Completed a line
            currentLine.push_back(newPos);
            completeLine();
            drawing = false;
        } else if (drawing) {
            // Check for collision with Qix or own line
            if (checkQixCollision() || checkLineCollision(newPos)) {
                lives--;
                drawing = false;
                currentLine.clear();
                player = {0, SCREEN_HEIGHT/2.0f};
                return;
            }
        }

        if (!(player == newPos)) {
            if (drawing) currentLine.push_back(newPos);
            player = newPos;
        }
    }

    bool checkQixCollision() {
        // Check if any Qix segment is close to the current line
        for (const auto& seg : qix.segments) {
            for (const auto& pt : currentLine) {
                float dist = sqrt(pow(pt.x - seg.x, 2) + pow(pt.y - seg.y, 2));
                if (dist < 8) return true;
            }
        }

        // Also check line segments of the Qix
        for (size_t i = 0; i < qix.segments.size(); i++) {
            size_t next = (i + 1) % qix.segments.size();
            Point a = qix.segments[i];
            Point b = qix.segments[next];

            for (const auto& pt : currentLine) {
                // Distance from point to line segment
                float dx = b.x - a.x;
                float dy = b.y - a.y;
                float len2 = dx*dx + dy*dy;
                if (len2 == 0) continue;

                float t = std::max(0.0f, std::min(1.0f,
                    ((pt.x - a.x) * dx + (pt.y - a.y) * dy) / len2));
                float projX = a.x + t * dx;
                float projY = a.y + t * dy;
                float dist = sqrt(pow(pt.x - projX, 2) + pow(pt.y - projY, 2));

                if (dist < 8) return true;
            }
        }

        return false;
    }

    bool checkLineCollision(const Point& pt) {
        for (const auto& linePt : currentLine) {
            if (pt == linePt) return true;
        }
        return false;
    }

    void completeLine() {
        // Mark line as border
        for (const auto& pt : currentLine) {
            int ix = (int)pt.x, iy = (int)pt.y;
            border[ix][iy] = true;
        }

        // Flood fill to find areas
        floodFillAreas();
    }

    void floodFillAreas() {
        std::vector<std::vector<bool>> visited(SCREEN_WIDTH,
                                                std::vector<bool>(SCREEN_HEIGHT, false));

        // Find which area contains the Qix
        for (const auto& seg : qix.segments) {
            int qixX = (int)seg.x, qixY = (int)seg.y;
            if (qixX >= 0 && qixX < SCREEN_WIDTH && qixY >= 0 && qixY < SCREEN_HEIGHT) {
                if (!border[qixX][qixY] && !claimed[qixX][qixY]) {
                    // Mark Qix area
                    std::queue<Point> q;
                    q.push({(float)qixX, (float)qixY});
                    visited[qixX][qixY] = true;


                    while (!q.empty()) {
                        Point p = q.front();
                        q.pop();

                        for (int dx = -1; dx <= 1; dx++) {
                            for (int dy = -1; dy <= 1; dy++) {
                                if (abs(dx) + abs(dy) != 1) continue; // Only 4-way
                                int nx = (int)p.x + dx, ny = (int)p.y + dy;
                                if (nx >= 0 && nx < SCREEN_WIDTH && ny >= 0 && ny < SCREEN_HEIGHT) {
                                    if (!visited[nx][ny] && !border[nx][ny] && !claimed[nx][ny]) {
                                        visited[nx][ny] = true;
                                        q.push({(float)nx, (float)ny});
                                    }
                                }
                            }
                        }
                    }
                    break;
                }
            }
        }

        // Fill unvisited areas
        int total = SCREEN_WIDTH * SCREEN_HEIGHT;
        int claimedCount = 0;
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            for (int y = 0; y < SCREEN_HEIGHT; y++) {
                if (!visited[x][y] && !claimed[x][y] && !border[x][y]) {
                    claimed[x][y] = true;
                }
                if (claimed[x][y]) claimedCount++;
            }
        }

        percentClaimed = (100.0f * claimedCount) / total;
    }

    void update() {
        qix.update();

        // Check if Qix hits claimed area (lose condition)
        for (const auto& seg : qix.segments) {
            int ix = (int)seg.x, iy = (int)seg.y;
            if (ix >= 0 && ix < SCREEN_WIDTH && iy >= 0 && iy < SCREEN_HEIGHT) {
                if (claimed[ix][iy]) {
                    lives--;
                    // Reset Qix position
                    //qix = Qix();
                    break;
                }
            }
        }
    }

    void render() {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);

        // Draw claimed area
        SDL_SetRenderDrawColor(renderer, 0, 100, 200, 255);
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            for (int y = 0; y < SCREEN_HEIGHT; y++) {
                if (claimed[x][y]) {
                    SDL_RenderDrawPoint(renderer, x, y);
                }
            }
        }

        // Draw border
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            for (int y = 0; y < SCREEN_HEIGHT; y++) {
                if (border[x][y]) {
                    SDL_RenderDrawPoint(renderer, x, y);
                }
            }
        }

        // Draw current line
        if (drawing) {
            SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
            for (const auto& pt : currentLine) {
                SDL_Rect r = {(int)pt.x-1, (int)pt.y-1, 3, 3};
                SDL_RenderFillRect(renderer, &r);
            }
        }

        // Draw Qix as connected line segments
        SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
        for (size_t i = 0; i < qix.segments.size(); i++) {
            size_t next = (i + 1) % qix.segments.size();
            SDL_RenderDrawLine(renderer,
                             (int)qix.segments[i].x, (int)qix.segments[i].y,
                             (int)qix.segments[next].x, (int)qix.segments[next].y);

            // Draw dots at segment points
            SDL_Rect dot = {(int)qix.segments[i].x - 2, (int)qix.segments[i].y - 2, 4, 4};
            SDL_RenderFillRect(renderer, &dot);
        }

        // Draw player
        SDL_SetRenderDrawColor(renderer, 0, 255, 0, 255);
        SDL_Rect playerRect = {(int)player.x - 3, (int)player.y - 3, 6, 6};
        SDL_RenderFillRect(renderer, &playerRect);

        // Draw UI
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "Lives: %d  Claimed: %.1f%%", lives, percentClaimed);
        // Note: For full text rendering, you'd need SDL_ttf

        SDL_RenderPresent(renderer);
    }

    void run() {
        while (running && lives > 0 && percentClaimed < 75) {
            handleInput();
            update();
            render();
            SDL_Delay(16);
        }

        // Game over screen
        SDL_Delay(2000);
    }

    void cleanup() {
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
    }
};

int main(int, char*[]) {
    QixGame game;

    if (!game.init()) {
        return 1;
    }

    game.run();
    game.cleanup();

    return 0;
}
