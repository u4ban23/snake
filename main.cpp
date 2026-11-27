#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace {
constexpr int SCREEN_W = 900;
constexpr int SCREEN_H = 720;
constexpr int CELL = 24;
constexpr int COLS = 25;
constexpr int ROWS = 25;
constexpr int BOARD_X = (SCREEN_W - COLS * CELL) / 2;
constexpr int BOARD_Y = 100;

struct Point { int x, y; };
enum class Mode { Menu, Playing, Paused, GameOver };
enum class GameMode { Classic, Zen, Rush };

SDL_Renderer* renderer = nullptr;
std::mt19937 randomEngine(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
std::vector<Point> snake;
Point direction{1, 0}, nextDirection{1, 0}, food{}, goldenApple{}, bonusApple{};
std::vector<Point> bombs;
bool hasGoldenApple = false, hasBonusApple = false;
Mode mode = Mode::Menu;
GameMode gameMode = GameMode::Classic;
int score = 0;
int bestScore = 0;
float moveTimer = 0.0f;
float shieldTimer = 0.0f, bombTimer = 0.0f, goldenTimer = 0.0f, bonusTimer = 0.0f;
float boostTimer = 0.0f, boostSpawnTimer = 15.0f, rushTimer = 60.0f;
Point boostApple{};
bool hasBoostApple = false;
int snakeColorChoice = 0, hatChoice = 0;
int menuSelection = 0;
const std::array<SDL_Color, 5> snakeColors{{
    {116, 229, 167, 255}, {100, 180, 255, 255}, {255, 135, 190, 255},
    {255, 190, 90, 255}, {190, 145, 255, 255}
}};
const std::array<std::string, 5> snakeColorNames{{"MINT", "BLUE", "PINK", "ORANGE", "PURPLE"}};
const std::array<std::string, 4> hatNames{{"NONE", "CAP", "CROWN", "WIZARD"}};
const std::array<std::string, 3> gameModeNames{{"CLASSIC", "ZEN", "RUSH"}};

void saveProgress() {
    char* prefPath = SDL_GetPrefPath("OpenAI", "Snake");
    if (!prefPath) return;
    std::ofstream file(std::string(prefPath) + "save.txt", std::ios::trunc);
    if (file) file << snakeColorChoice << ' ' << hatChoice << ' ' << static_cast<int>(gameMode) << ' ' << bestScore;
    SDL_free(prefPath);
}
void loadProgress() {
    char* prefPath = SDL_GetPrefPath("OpenAI", "Snake");
    if (!prefPath) return;
    std::ifstream file(std::string(prefPath) + "save.txt");
    int colorChoice = 0, loadedHat = 0, loadedMode = 0, loadedBest = 0;
    if (file >> colorChoice >> loadedHat >> loadedMode >> loadedBest) {
        if (colorChoice >= 0 && colorChoice < static_cast<int>(snakeColors.size())) snakeColorChoice = colorChoice;
        if (loadedHat >= 0 && loadedHat < static_cast<int>(hatNames.size())) hatChoice = loadedHat;
        if (loadedMode >= 0 && loadedMode < static_cast<int>(gameModeNames.size())) gameMode = static_cast<GameMode>(loadedMode);
        bestScore = std::max(0, loadedBest);
    }
    SDL_free(prefPath);
}

void color(Uint8 r, Uint8 g, Uint8 b, Uint8 a = 255) { SDL_SetRenderDrawColor(renderer, r, g, b, a); }
void fill(float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b, Uint8 a = 255) {
    color(r, g, b, a);
    const SDL_FRect rect{x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}

// Compact 5x7 pixel font keeps the game self-contained (no SDL_ttf dependency).
std::array<uint8_t, 7> glyph(char c) {
    switch (c) {
        case 'A': return {14,17,17,31,17,17,17}; case 'B': return {30,17,17,30,17,17,30};
        case 'C': return {14,17,16,16,16,17,14}; case 'D': return {30,17,17,17,17,17,30};
        case 'E': return {31,16,16,30,16,16,31}; case 'F': return {31,16,16,30,16,16,16};
        case 'G': return {14,17,16,23,17,17,15}; case 'H': return {17,17,17,31,17,17,17};
        case 'I': return {14,4,4,4,4,4,14}; case 'J': return {7,2,2,2,18,18,12};
        case 'K': return {17,18,20,24,20,18,17}; case 'L': return {16,16,16,16,16,16,31};
        case 'M': return {17,27,21,21,17,17,17}; case 'N': return {17,25,21,19,17,17,17};
        case 'O': return {14,17,17,17,17,17,14}; case 'P': return {30,17,17,30,16,16,16};
        case 'Q': return {14,17,17,17,21,18,13}; case 'R': return {30,17,17,30,20,18,17};
        case 'S': return {15,16,16,14,1,1,30}; case 'T': return {31,4,4,4,4,4,4};
        case 'U': return {17,17,17,17,17,17,14}; case 'V': return {17,17,17,17,17,10,4};
        case 'W': return {17,17,17,21,21,21,10}; case 'X': return {17,17,10,4,10,17,17};
        case 'Y': return {17,17,10,4,4,4,4}; case 'Z': return {31,1,2,4,8,16,31};
        case '0': return {14,17,19,21,25,17,14}; case '1': return {4,12,4,4,4,4,14};
        case '2': return {14,17,1,2,4,8,31}; case '3': return {30,1,1,14,1,1,30};
        case '4': return {2,6,10,18,31,2,2}; case '5': return {31,16,16,30,1,1,30};
        case '6': return {14,16,16,30,17,17,14}; case '7': return {31,1,2,4,8,8,8};
        case '8': return {14,17,17,14,17,17,14}; case '9': return {14,17,17,15,1,1,14};
        case ':': return {0,4,4,0,4,4,0}; case '!': return {4,4,4,4,4,0,4};
        case '-': return {0,0,0,31,0,0,0}; case '.': return {0,0,0,0,0,12,12};
        case '/': return {1,2,2,4,8,8,16}; case '+': return {0,4,4,31,4,4,0};
        default: return {0,0,0,0,0,0,0};
    }
}

void text(const std::string& value, float x, float y, int scale, SDL_Color tint) {
    color(tint.r, tint.g, tint.b, tint.a);
    float cursor = x;
    for (char raw : value) {
        const char c = raw >= 'a' && raw <= 'z' ? static_cast<char>(raw - 'a' + 'A') : raw;
        const auto rows = glyph(c);
        for (int row = 0; row < 7; ++row) for (int col = 0; col < 5; ++col) {
            if ((rows[row] & (1 << (4 - col))) == 0) continue;
            const SDL_FRect pixel{cursor + static_cast<float>(col * scale), y + static_cast<float>(row * scale),
                                  static_cast<float>(scale - 1), static_cast<float>(scale - 1)};
            SDL_RenderFillRect(renderer, &pixel);
        }
        cursor += static_cast<float>(6 * scale);
    }
}

bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
bool occupied(Point p) {
    return std::any_of(snake.begin(), snake.end(), [p](Point s) { return same(s, p); }) ||
           std::any_of(bombs.begin(), bombs.end(), [p](Point b) { return same(b, p); }) ||
           same(food, p) || (hasGoldenApple && same(goldenApple, p)) || (hasBonusApple && same(bonusApple, p)) ||
           (hasBoostApple && same(boostApple, p));
}
Point randomEmptyCell() {
    std::uniform_int_distribution<int> xDist(0, COLS - 1), yDist(0, ROWS - 1);
    Point p{};
    do { p = {xDist(randomEngine), yDist(randomEngine)}; } while (occupied(p));
    return p;
}
void placeFood() { food = randomEmptyCell(); }

void reset() {
    snake = {{COLS / 2, ROWS / 2}, {COLS / 2 - 1, ROWS / 2}, {COLS / 2 - 2, ROWS / 2}};
    direction = nextDirection = {1, 0};
    score = 0;
    moveTimer = 0.0f;
    shieldTimer = 0.0f;
    bombTimer = 0.0f;
    goldenTimer = 8.0f;
    bonusTimer = 12.0f;
    boostTimer = 0.0f;
    boostSpawnTimer = 15.0f;
    rushTimer = 60.0f;
    bombs.clear();
    hasGoldenApple = hasBonusApple = hasBoostApple = false;
    if (gameMode != GameMode::Zen) for (int i = 0; i < 3; ++i) bombs.push_back(randomEmptyCell());
    placeFood();
    mode = Mode::Playing;
}

void setDirection(int x, int y) {
    if (x != -direction.x || y != -direction.y) nextDirection = {x, y};
}

void update(float dt) {
    if (mode != Mode::Playing) return;
    if (gameMode == GameMode::Rush) {
        rushTimer = std::max(0.0f, rushTimer - dt);
        if (rushTimer <= 0.0f) { mode = Mode::GameOver; return; }
    }
    shieldTimer = std::max(0.0f, shieldTimer - dt);
    boostTimer = std::max(0.0f, boostTimer - dt);
    bombTimer += dt;
    goldenTimer -= dt;
    bonusTimer -= dt;
    boostSpawnTimer -= dt;
    if (gameMode != GameMode::Zen && bombTimer >= (gameMode == GameMode::Rush ? 3.5f : 5.0f) && bombs.size() < 7) { bombs.push_back(randomEmptyCell()); bombTimer = 0.0f; }
    if (gameMode != GameMode::Zen && goldenTimer <= 0.0f && !hasGoldenApple) { goldenApple = randomEmptyCell(); hasGoldenApple = true; goldenTimer = 11.0f; }
    if (bonusTimer <= 0.0f && !hasBonusApple) { bonusApple = randomEmptyCell(); hasBonusApple = true; bonusTimer = 13.0f; }
    if (boostSpawnTimer <= 0.0f && !hasBoostApple) { boostApple = randomEmptyCell(); hasBoostApple = true; boostSpawnTimer = 18.0f; }
    moveTimer += dt;
    const float baseStep = gameMode == GameMode.Rush ? 0.12f : 0.145f;
    const float step = std::max(0.055f, baseStep - static_cast<float>(score) * 0.0015f - (boostTimer > 0.0f ? 0.045f : 0.0f));
    if (moveTimer < step) return;
    moveTimer -= step;
    direction = nextDirection;
    Point head{snake.front().x + direction.x, snake.front().y + direction.y};
    if (gameMode == GameMode::Zen) {
        head.x = (head.x + COLS) % COLS;
        head.y = (head.y + ROWS) % ROWS;
    }
    const bool eating = same(head, food) || (hasGoldenApple && same(head, goldenApple)) ||
                        (hasBonusApple && same(head, bonusApple)) || (hasBoostApple && same(head, boostApple));
    const auto bomb = std::find_if(bombs.begin(), bombs.end(), [head](Point p) { return same(head, p); });
    if (bomb != bombs.end()) {
        if (shieldTimer <= 0.0f) { mode = Mode::GameOver; return; }
        bombs.erase(bomb);
    }
    const size_t bodyEnd = snake.size() - (eating ? 0U : 1U);
    if (head.x < 0 || head.x >= COLS || head.y < 0 || head.y >= ROWS ||
        std::any_of(snake.begin(), snake.begin() + static_cast<std::ptrdiff_t>(bodyEnd),
                    [head](Point p) { return p.x == head.x && p.y == head.y; })) {
        mode = Mode::GameOver;
        return;
    }
    snake.insert(snake.begin(), head);
    if (same(head, food)) { ++score; placeFood(); }
    else if (hasGoldenApple && same(head, goldenApple)) {
        score += 2; shieldTimer = 8.0f; hasGoldenApple = false; goldenTimer = 13.0f;
    } else if (hasBonusApple && same(head, bonusApple)) {
        score += 3; hasBonusApple = false; bonusTimer = 15.0f;
    } else if (hasBoostApple && same(head, boostApple)) {
        score += 2; boostTimer = 6.0f; hasBoostApple = false; boostSpawnTimer = 18.0f;
    }
    if (score > bestScore) { bestScore = score; saveProgress(); }
    if (!eating) snake.pop_back();
}

void draw() {
    color(12, 17, 23); SDL_RenderClear(renderer);
    text("SNAKE", 44, 30, 5, {116, 229, 167, 255});
    text("SCORE", 690, 25, 2, {132, 148, 163, 255});
    text(std::to_string(score), 690, 45, 4, {244, 247, 250, 255});
    text("BEST " + std::to_string(bestScore), 500, 30, 2, {255, 211, 92, 255});
    const std::string status = gameMode == GameMode::Rush
        ? "TIME " + std::to_string(static_cast<int>(rushTimer + 0.99f)) + "S"
        : shieldTimer > 0.0f ? "SHIELD " + std::to_string(static_cast<int>(shieldTimer + 0.99f)) + "S"
                             : boostTimer > 0.0f ? "BOOST " + std::to_string(static_cast<int>(boostTimer + 0.99f)) + "S" : gameModeNames[static_cast<int>(gameMode)];
    text(status, 500, 55, 1, (shieldTimer > 0.0f || boostTimer > 0.0f || gameMode == GameMode::Rush) ? SDL_Color{255, 211, 92, 255} : SDL_Color{132, 148, 163, 255});
    text("ARROWS/WASD MOVE  P PAUSE  R RESTART", 44, 72, 1, {117, 132, 147, 255});

    fill(BOARD_X - 2, BOARD_Y - 2, COLS * CELL + 4, ROWS * CELL + 4, 39, 52, 62);
    fill(BOARD_X, BOARD_Y, COLS * CELL, ROWS * CELL, 20, 29, 36);
    color(29, 40, 48);
    for (int x = 0; x <= COLS; ++x) SDL_RenderLine(renderer, static_cast<float>(BOARD_X + x * CELL), static_cast<float>(BOARD_Y), static_cast<float>(BOARD_X + x * CELL), static_cast<float>(BOARD_Y + ROWS * CELL));
    for (int y = 0; y <= ROWS; ++y) SDL_RenderLine(renderer, static_cast<float>(BOARD_X), static_cast<float>(BOARD_Y + y * CELL), static_cast<float>(BOARD_X + COLS * CELL), static_cast<float>(BOARD_Y + y * CELL));

    const float fx = static_cast<float>(BOARD_X + food.x * CELL), fy = static_cast<float>(BOARD_Y + food.y * CELL);
    fill(fx + 4, fy + 4, CELL - 8, CELL - 8, 255, 104, 107);
    fill(fx + 12, fy + 1, 4, 5, 116, 229, 167);
    for (Point b : bombs) {
        const float bx = static_cast<float>(BOARD_X + b.x * CELL), by = static_cast<float>(BOARD_Y + b.y * CELL);
        fill(bx + 3, by + 3, CELL - 6, CELL - 6, 220, 70, 65);
        fill(bx + 10, by + 1, 5, 4, 255, 190, 90);
    }
    if (hasGoldenApple) {
        const float ax = static_cast<float>(BOARD_X + goldenApple.x * CELL), ay = static_cast<float>(BOARD_Y + goldenApple.y * CELL);
        fill(ax + 4, ay + 4, CELL - 8, CELL - 8, 255, 211, 60);
        fill(ax + 12, ay + 1, 4, 5, 116, 229, 167);
    }
    if (hasBonusApple) {
        const float ax = static_cast<float>(BOARD_X + bonusApple.x * CELL), ay = static_cast<float>(BOARD_Y + bonusApple.y * CELL);
        fill(ax + 4, ay + 4, CELL - 8, CELL - 8, 70, 170, 255);
        fill(ax + 12, ay + 1, 4, 5, 116, 229, 167);
    }
    if (hasBoostApple) {
        const float ax = static_cast<float>(BOARD_X + boostApple.x * CELL), ay = static_cast<float>(BOARD_Y + boostApple.y * CELL);
        fill(ax + 4, ay + 4, CELL - 8, CELL - 8, 90, 245, 220);
        fill(ax + 12, ay + 3, 4, 7, 235, 255, 255);
        fill(ax + 9, ay + 9, 7, 4, 235, 255, 255);
        fill(ax + 11, ay + 12, 4, 7, 235, 255, 255);
    }
    for (size_t i = 0; i < snake.size(); ++i) {
        const Point p = snake[i];
        const float x = static_cast<float>(BOARD_X + p.x * CELL), y = static_cast<float>(BOARD_Y + p.y * CELL);
        const SDL_Color bodyColor = snakeColors[snakeColorChoice];
        if (i == 0) {
            fill(x + 2, y + 2, CELL - 4, CELL - 4, bodyColor.r, bodyColor.g, bodyColor.b);
            if (hatChoice == 1) {
                fill(x + 3, y + 1, 18, 5, 70, 130, 255);
                fill(x + 6, y - 3, 12, 5, 70, 130, 255);
            } else if (hatChoice == 2) {
                fill(x + 3, y + 1, 18, 4, 255, 211, 60);
                fill(x + 4, y - 4, 4, 6, 255, 211, 60);
                fill(x + 10, y - 4, 4, 6, 255, 211, 60);
                fill(x + 16, y - 4, 4, 6, 255, 211, 60);
            } else if (hatChoice == 3) {
                fill(x + 4, y + 1, 16, 4, 160, 90, 230);
                fill(x + 7, y - 4, 10, 5, 160, 90, 230);
                fill(x + 10, y - 10, 5, 7, 160, 90, 230);
            }
            // Small eyes follow the direction of travel.
            const float ex = direction.x == 1 ? x + 16 : direction.x == -1 ? x + 5 : x + 7;
            const float ey = direction.y == 1 ? y + 16 : direction.y == -1 ? y + 5 : y + 7;
            fill(ex, ey, 3, 3, 20, 29, 36);
            if (direction.x == 0) fill(x + 15, ey, 3, 3, 20, 29, 36);
            if (direction.y == 0) fill(ex, y + 15, 3, 3, 20, 29, 36);
        } else fill(x + 3, y + 3, CELL - 6, CELL - 6,
                    static_cast<Uint8>(bodyColor.r * 0.72f), static_cast<Uint8>(bodyColor.g * 0.82f), static_cast<Uint8>(bodyColor.b * 0.78f));
    }

    if (mode == Mode::Menu || mode == Mode::Paused || mode == Mode::GameOver) {
        fill(BOARD_X, BOARD_Y, COLS * CELL, ROWS * CELL, 7, 11, 16, 190);
        if (mode == Mode::Menu) {
            const SDL_Color selected{255, 211, 92, 255};
            text("SNAKE ARCADE", BOARD_X + 155, BOARD_Y + 35, 4, {116, 229, 167, 255});
            text("MAKE IT YOURS", BOARD_X + 215, BOARD_Y + 78, 2, {225, 232, 238, 255});
            const std::array<std::string, 4> options{{
                "COLOR: " + snakeColorNames[snakeColorChoice], "HAT: " + hatNames[hatChoice],
                "MODE: " + gameModeNames[static_cast<int>(gameMode)], "START GAME"
            }};
            for (int row = 0; row < static_cast<int>(options.size()); ++row) {
                const float rowY = BOARD_Y + 135.0f + static_cast<float>(row * 42);
                if (menuSelection == row) fill(BOARD_X + 135, rowY - 4, 330, 31, 29, 47, 57);
                text(options[row], BOARD_X + 155, rowY, 2,
                     menuSelection == row ? selected : SDL_Color{225, 232, 238, 255});
            }
            const float px = BOARD_X + 270.0f, py = BOARD_Y + 325.0f;
            const SDL_Color body = snakeColors[snakeColorChoice];
            fill(px, py + 12, 50, 28, body.r, body.g, body.b);
            fill(px + 46, py + 2, 30, 38, body.r, body.g, body.b);
            fill(px + 64, py + 12, 4, 4, 20, 29, 36);
            fill(px + 72, py + 12, 4, 4, 20, 29, 36);
            if (hatChoice == 1) {
                fill(px + 48, py - 2, 27, 7, 70, 130, 255);
                fill(px + 54, py - 10, 17, 9, 70, 130, 255);
            } else if (hatChoice == 2) {
                fill(px + 49, py - 5, 26, 8, 255, 211, 60);
                fill(px + 51, py - 13, 5, 9, 255, 211, 60);
                fill(px + 60, py - 13, 5, 9, 255, 211, 60);
                fill(px + 69, py - 13, 5, 9, 255, 211, 60);
            } else if (hatChoice == 3) {
                fill(px + 49, py - 4, 25, 6, 160, 90, 230);
                fill(px + 56, py - 10, 12, 7, 160, 90, 230);
                fill(px + 59, py - 19, 6, 10, 160, 90, 230);
            }
            text("W/S SELECT  A/D CHANGE", BOARD_X + 155, BOARD_Y + 405, 1, {132, 148, 163, 255});
            text("ENTER STARTS GAME", BOARD_X + 190, BOARD_Y + 425, 1, {225, 232, 238, 255});
            text("GOLD SHIELD  BLUE BONUS  CYAN SPEED", BOARD_X + 105, BOARD_Y + 460, 1, {132, 148, 163, 255});
        } else {
        const std::string title = mode == Mode::Paused ? "PAUSED" : "GAME OVER";
        const std::string hint = mode == Mode::Paused ? "PRESS P TO RESUME" : "PRESS R TO PLAY AGAIN";
        const int titleScale = 4;
        const float titleX = BOARD_X + (COLS * CELL - static_cast<int>(title.size()) * 6 * titleScale) / 2.0f;
        const float hintX = BOARD_X + (COLS * CELL - static_cast<int>(hint.size()) * 6 * 2) / 2.0f;
        text(title, titleX, BOARD_Y + 230, titleScale, mode == Mode::GameOver ? SDL_Color{255, 125, 125, 255} : SDL_Color{116, 229, 167, 255});
        text(hint, hintX, BOARD_Y + 280, 2, {225, 232, 238, 255});
        if (mode == Mode::GameOver) {
            const std::string finalScore = "SCORE: " + std::to_string(score);
            text(finalScore, BOARD_X + (COLS * CELL - static_cast<int>(finalScore.size()) * 12) / 2.0f, BOARD_Y + 315, 2, {132, 148, 163, 255});
        }
        }
    }
    SDL_RenderPresent(renderer);
}
} // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    SDL_Window* window = nullptr;
    if (!SDL_CreateWindowAndRenderer("Snake", SCREEN_W, SCREEN_H, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
        SDL_Quit(); return 1;
    }
    loadProgress();
    reset(); mode = Mode::Menu;
    bool running = true;
    Uint64 previous = SDL_GetTicks();
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) running = false;
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) continue;
            const SDL_Keycode key = event.key.key;
            if (key == SDLK_ESCAPE) running = false;
            else if (mode == Mode::Menu) {
                if (key == SDLK_W || key == SDLK_UP) menuSelection = (menuSelection + 3) % 4;
                else if (key == SDLK_S || key == SDLK_DOWN) menuSelection = (menuSelection + 1) % 4;
                else if (key == SDLK_A || key == SDLK_LEFT || key == SDLK_D || key == SDLK_RIGHT) {
                    const int delta = (key == SDLK_A || key == SDLK_LEFT) ? -1 : 1;
                    if (menuSelection == 0) snakeColorChoice = (snakeColorChoice + delta + static_cast<int>(snakeColors.size())) % static_cast<int>(snakeColors.size());
                    else if (menuSelection == 1) hatChoice = (hatChoice + delta + static_cast<int>(hatNames.size())) % static_cast<int>(hatNames.size());
                    else if (menuSelection == 2) gameMode = static_cast<GameMode>((static_cast<int>(gameMode) + delta + static_cast<int>(gameModeNames.size())) % static_cast<int>(gameModeNames.size()));
                    saveProgress();
                } else if (key == SDLK_RETURN || key == SDLK_SPACE) reset();
            }
            else if (key == SDLK_R) reset();
            else if (key == SDLK_M && (mode == Mode::Paused || mode == Mode::GameOver)) { mode = Mode::Menu; menuSelection = 0; }
            else if (key == SDLK_P && mode == Mode::Playing) mode = Mode::Paused;
            else if (key == SDLK_P && mode == Mode::Paused) mode = Mode::Playing;
            else if ((key == SDLK_SPACE || key == SDLK_RETURN) && mode == Mode::GameOver) reset();
            else if (key == SDLK_UP || key == SDLK_W) setDirection(0, -1);
            else if (key == SDLK_DOWN || key == SDLK_S) setDirection(0, 1);
            else if (key == SDLK_LEFT || key == SDLK_A) setDirection(-1, 0);
            else if (key == SDLK_RIGHT || key == SDLK_D) setDirection(1, 0);
        }
        const Uint64 now = SDL_GetTicks();
        const float dt = std::min(static_cast<float>(now - previous) / 1000.0f, 0.1f);
        previous = now;
        update(dt);
        draw();
        SDL_Delay(8);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
