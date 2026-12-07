#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace {

constexpr int SCREEN_WIDTH = 800;
constexpr int SCREEN_HEIGHT = 560;
constexpr int HUD_HEIGHT = 52;
constexpr int STARTING_LIVES = 3;
constexpr float MAX_BALL_SPEED = 760.0f;
constexpr float PI_F = 3.14159265f;

enum class GameMode {
    Menu,
    Ready,
    Playing,
    Paused,
    LevelClear,
    Victory,
    GameOver
};

enum class BrickPattern {
    Full,
    Checker,
    Arch,
    Fortress,
    Laser
};

struct LevelConfig {
    int level;
    const char* name;
    const char* difficulty;
    const char* description;
    float paddleWidth;
    float paddleSpeed;
    float ballSpeed;
    float speedRampPerHit;
    int rows;
    int cols;
    BrickPattern pattern;
};

const std::vector<LevelConfig> LEVELS = {
    {1, "Kitten Nap",    "Easy",   "Wide gray cat paddle, gentle ball, 3 rows of soft bricks.",
     144.0f, 520.0f, 310.0f, 0.0f, 3, 9,  BrickPattern::Full},
    {2, "Curious Cat",   "Normal", "Slightly faster ball with sturdy 2-hit bricks mixed in.",
     126.0f, 560.0f, 365.0f, 0.5f, 4, 10, BrickPattern::Checker},
    {3, "Alley Prowler", "Medium", "Narrower paddle and an arched wall with armored bricks.",
     110.0f, 600.0f, 425.0f, 1.0f, 5, 10, BrickPattern::Arch},
    {4, "Night Hunter",  "Hard",   "Fast yarn ball and tough 3-hit bricks at the top.",
     96.0f,  640.0f, 485.0f, 1.5f, 6, 11, BrickPattern::Fortress},
    {5, "Laser Chase",   "Expert", "Compact nimble cat, rapid ball, and accelerating rallies.",
     82.0f,  700.0f, 550.0f, 2.2f, 6, 12, BrickPattern::Laser}
};

struct Paddle {
    float x = 0.0f;
    float y = 0.0f;
    float width = 144.0f;
    float height = 22.0f;
    float speed = 520.0f;
    float boopTimer = 0.0f; // Short bounce animation when hitting the ball

    Rectangle Rect() const {
        return {x, y, width, height};
    }
};

struct Ball {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 9.0f;
    float speed = 310.0f;
};

struct Brick {
    Rectangle rect{};
    int hp = 1;
    int maxHp = 1;
    Color color{};
    float hitFlash = 0.0f;
};

struct Particle {
    Vector2 pos{};
    Vector2 vel{};
    float life = 0.0f;
    float maxLife = 0.5f;
    float size = 3.0f;
    Color color{};
};

struct GameState {
    GameMode mode = GameMode::Menu;
    int selectedLevelIndex = 0;
    int levelIndex = 0;
    int score = 0;
    int lives = STARTING_LIVES;
    bool usingMouse = false;
    Paddle paddle{};
    Ball ball{};
    std::vector<Brick> bricks;
    std::vector<Particle> particles;
};

float ClampFloat(float value, float minVal, float maxVal) {
    return std::max(minVal, std::min(maxVal, value));
}

void DrawTriangleSafe(Vector2 a, Vector2 b, Vector2 c, Color color) {
    // Raylib 2D expects screen-space counter-clockwise winding (negative 2D cross product).
    const float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) {
        std::swap(b, c);
    }
    DrawTriangle(a, b, c, color);
}

int GetBrickHpForCell(const LevelConfig& cfg, int row, int col) {
    switch (cfg.pattern) {
        case BrickPattern::Full:
            return 1;
        case BrickPattern::Checker:
            return (row == 0 && (row + col) % 2 == 0) ? 2 : 1;
        case BrickPattern::Arch: {
            const float center = static_cast<float>(cfg.cols - 1) / 2.0f;
            if (row == cfg.rows - 1 && std::fabs(static_cast<float>(col) - center) < 1.5f) {
                return 0;
            }
            if (row <= 1 && (col == 0 || col == cfg.cols - 1 || (row + col) % 2 == 0)) {
                return 2;
            }
            return 1;
        }
        case BrickPattern::Fortress:
            if (row == 0) return 3;
            if (row <= 2 && col % 2 == 0) return 2;
            if (row == cfg.rows - 1 && (col == 2 || col == cfg.cols - 3)) return 0;
            return 1;
        case BrickPattern::Laser:
            if (row == 0) return 3;
            if (row == 1 || (row == 2 && col % 2 == 1)) return 2;
            if (row == 4 && (col == 0 || col == cfg.cols - 1)) return 2;
            return 1;
    }
    return 1;
}

Color GetBrickColor(int hp, int row, int col) {
    static const Color tier1[] = {
        {255, 140, 105, 255},
        {255, 190, 118, 255},
        {123, 237, 159, 255},
        {112, 161, 255, 255},
        {236, 204, 104, 255}
    };
    static const Color tier2[] = {
        {83, 82, 237, 255},
        {55, 66, 250, 255},
        {30, 144, 255, 255}
    };
    static const Color tier3[] = {
        {255, 71, 87, 255},
        {232, 65, 24, 255}
    };

    const int index = row + col;
    if (hp >= 3) return tier3[index % 2];
    if (hp == 2) return tier2[index % 3];
    return tier1[index % 5];
}

std::vector<Brick> CreateBricks(const LevelConfig& cfg) {
    std::vector<Brick> bricks;
    const float sideMargin = 36.0f;
    const float topMargin = static_cast<float>(HUD_HEIGHT) + 28.0f;
    const float gap = 7.0f;
    const float usableWidth = static_cast<float>(SCREEN_WIDTH) - sideMargin * 2.0f - gap * static_cast<float>(cfg.cols - 1);
    const float brickWidth = std::floor(usableWidth / static_cast<float>(cfg.cols));
    const float totalGridWidth = brickWidth * static_cast<float>(cfg.cols) + gap * static_cast<float>(cfg.cols - 1);
    const float offsetX = std::floor((static_cast<float>(SCREEN_WIDTH) - totalGridWidth) / 2.0f);
    const float brickHeight = 22.0f;

    for (int r = 0; r < cfg.rows; ++r) {
        for (int c = 0; c < cfg.cols; ++c) {
            const int hp = GetBrickHpForCell(cfg, r, c);
            if (hp <= 0) continue;

            Brick b;
            b.rect = {
                offsetX + static_cast<float>(c) * (brickWidth + gap),
                topMargin + static_cast<float>(r) * (brickHeight + gap),
                brickWidth,
                brickHeight
            };
            b.hp = hp;
            b.maxHp = hp;
            b.color = GetBrickColor(hp, r, c);
            bricks.push_back(b);
        }
    }
    return bricks;
}

void ParkBallOnPaddle(GameState& state) {
    state.ball.pos.x = state.paddle.x + state.paddle.width * 0.5f;
    state.ball.pos.y = state.paddle.y - state.ball.radius - 14.0f;
}

void ResetPaddleAndBall(GameState& state) {
    const LevelConfig& cfg = LEVELS[state.levelIndex];
    state.paddle.width = cfg.paddleWidth;
    state.paddle.speed = cfg.paddleSpeed;
    state.paddle.x = (static_cast<float>(SCREEN_WIDTH) - state.paddle.width) * 0.5f;
    state.paddle.y = static_cast<float>(SCREEN_HEIGHT) - 44.0f;
    state.paddle.boopTimer = 0.0f;

    state.ball.speed = cfg.ballSpeed;
    state.ball.vel = {0.0f, 0.0f};
    ParkBallOnPaddle(state);
}

void StartLevel(GameState& state, int levelIndex, bool resetScoreAndLives) {
    state.levelIndex = levelIndex;
    state.selectedLevelIndex = levelIndex;
    if (resetScoreAndLives) {
        state.score = 0;
        state.lives = STARTING_LIVES;
    }
    state.particles.clear();
    state.bricks = CreateBricks(LEVELS[state.levelIndex]);
    ResetPaddleAndBall(state);
    state.mode = GameMode::Ready;
}

void LaunchBall(GameState& state) {
    if (state.mode != GameMode::Ready) return;
    const LevelConfig& cfg = LEVELS[state.levelIndex];
    const float randomDeg = static_cast<float>(GetRandomValue(-18, 18));
    const float angle = randomDeg * (PI_F / 180.0f);
    state.ball.speed = cfg.ballSpeed;
    state.ball.vel.x = std::sin(angle) * state.ball.speed;
    state.ball.vel.y = -std::cos(angle) * state.ball.speed;
    state.mode = GameMode::Playing;
}

void SpawnParticles(GameState& state, Vector2 origin, Color color, int count) {
    for (int i = 0; i < count; ++i) {
        const float angle = static_cast<float>(GetRandomValue(0, 359)) * (PI_F / 180.0f);
        const float spd = static_cast<float>(GetRandomValue(60, 220));
        Particle p;
        p.pos = origin;
        p.vel = {std::cos(angle) * spd, std::sin(angle) * spd};
        p.maxLife = 0.35f + static_cast<float>(GetRandomValue(0, 25)) / 100.0f;
        p.life = p.maxLife;
        p.size = 2.5f + static_cast<float>(GetRandomValue(0, 25)) / 10.0f;
        p.color = color;
        state.particles.push_back(p);
    }
}

void HandleBrickCollisions(GameState& state) {
    Ball& ball = state.ball;
    const LevelConfig& cfg = LEVELS[state.levelIndex];

    for (std::size_t i = 0; i < state.bricks.size(); ++i) {
        Brick& b = state.bricks[i];
        if (!CheckCollisionCircleRec(ball.pos, ball.radius, b.rect)) {
            continue;
        }

        const float closestX = ClampFloat(ball.pos.x, b.rect.x, b.rect.x + b.rect.width);
        const float closestY = ClampFloat(ball.pos.y, b.rect.y, b.rect.y + b.rect.height);
        const float dx = ball.pos.x - closestX;
        const float dy = ball.pos.y - closestY;

        if (std::fabs(dx) > std::fabs(dy)) {
            ball.vel.x = (dx >= 0.0f) ? std::fabs(ball.vel.x) : -std::fabs(ball.vel.x);
        } else {
            ball.vel.y = (dy >= 0.0f) ? std::fabs(ball.vel.y) : -std::fabs(ball.vel.y);
        }

        // Prevent nearly-horizontal infinite bounces
        const float minVy = ball.speed * 0.22f;
        if (std::fabs(ball.vel.y) < minVy) {
            ball.vel.y = (ball.vel.y >= 0.0f ? 1.0f : -1.0f) * minVy;
            const float mag = std::hypot(ball.vel.x, ball.vel.y);
            if (mag > 0.001f) {
                ball.vel.x = (ball.vel.x / mag) * ball.speed;
                ball.vel.y = (ball.vel.y / mag) * ball.speed;
            }
        }

        b.hp -= 1;
        b.hitFlash = 0.12f;

        if (b.hp <= 0) {
            state.score += 10 * b.maxHp * cfg.level;
            SpawnParticles(
                state,
                {b.rect.x + b.rect.width * 0.5f, b.rect.y + b.rect.height * 0.5f},
                b.color,
                12
            );
            state.bricks.erase(state.bricks.begin() + static_cast<std::ptrdiff_t>(i));

            if (cfg.speedRampPerHit > 0.0f) {
                ball.speed = std::min(MAX_BALL_SPEED, ball.speed + cfg.speedRampPerHit);
                const float mag = std::hypot(ball.vel.x, ball.vel.y);
                if (mag > 0.001f) {
                    ball.vel.x = (ball.vel.x / mag) * ball.speed;
                    ball.vel.y = (ball.vel.y / mag) * ball.speed;
                }
            }
        } else {
            state.score += 5 * cfg.level;
            SpawnParticles(state, {closestX, closestY}, WHITE, 5);
        }

        break;
    }
}

void UpdatePaddleInput(GameState& state, float dt) {
    const bool moveLeft = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A);
    const bool moveRight = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D);

    if (moveLeft && !moveRight) {
        state.usingMouse = false;
        state.paddle.x -= state.paddle.speed * dt;
    } else if (moveRight && !moveLeft) {
        state.usingMouse = false;
        state.paddle.x += state.paddle.speed * dt;
    } else {
        const Vector2 delta = GetMouseDelta();
        if (std::fabs(delta.x) > 0.5f) {
            state.usingMouse = true;
        }
        if (state.usingMouse) {
            state.paddle.x = GetMousePosition().x - state.paddle.width * 0.5f;
        }
    }

    state.paddle.x = ClampFloat(
        state.paddle.x,
        8.0f,
        static_cast<float>(SCREEN_WIDTH) - 8.0f - state.paddle.width
    );
}

void UpdateGame(GameState& state, float dt) {
    if (state.paddle.boopTimer > 0.0f) {
        state.paddle.boopTimer = std::max(0.0f, state.paddle.boopTimer - dt);
    }

    for (std::size_t i = 0; i < state.particles.size();) {
        Particle& p = state.particles[i];
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.vel.y += 260.0f * dt;
        p.life -= dt;
        if (p.life <= 0.0f) {
            state.particles.erase(state.particles.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }

    for (Brick& b : state.bricks) {
        if (b.hitFlash > 0.0f) {
            b.hitFlash = std::max(0.0f, b.hitFlash - dt);
        }
    }

    // Handle keyboard level selection on menu / game over / victory
    if (state.mode == GameMode::Menu || state.mode == GameMode::GameOver || state.mode == GameMode::Victory) {
        for (int key = KEY_ONE; key <= KEY_FIVE; ++key) {
            if (IsKeyPressed(key)) {
                state.selectedLevelIndex = key - KEY_ONE;
            }
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            StartLevel(state, state.selectedLevelIndex, true);
            return;
        }
    }

    if (state.mode == GameMode::LevelClear) {
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            StartLevel(state, state.levelIndex + 1, false);
        }
        return;
    }

    if (IsKeyPressed(KEY_P)) {
        if (state.mode == GameMode::Playing) {
            state.mode = GameMode::Paused;
            return;
        }
        if (state.mode == GameMode::Paused) {
            state.mode = GameMode::Playing;
            return;
        }
    }

    if (IsKeyPressed(KEY_M) &&
        (state.mode == GameMode::Ready || state.mode == GameMode::Playing || state.mode == GameMode::Paused)) {
        state.mode = GameMode::Menu;
        return;
    }

    if (state.mode != GameMode::Ready && state.mode != GameMode::Playing) {
        return;
    }

    UpdatePaddleInput(state, dt);

    if (state.mode == GameMode::Ready) {
        ParkBallOnPaddle(state);
        if (IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            LaunchBall(state);
        }
        return;
    }

    // Sub-stepped ball movement prevents tunneling at high speeds
    Ball& ball = state.ball;
    const float dist = std::hypot(ball.vel.x * dt, ball.vel.y * dt);
    const int steps = std::max(1, static_cast<int>(std::ceil(dist / 5.0f)));
    const float stepDt = dt / static_cast<float>(steps);

    for (int s = 0; s < steps; ++s) {
        ball.pos.x += ball.vel.x * stepDt;
        ball.pos.y += ball.vel.y * stepDt;

        // Left / Right walls
        if (ball.pos.x - ball.radius <= 0.0f) {
            ball.pos.x = ball.radius;
            ball.vel.x = std::fabs(ball.vel.x);
        } else if (ball.pos.x + ball.radius >= static_cast<float>(SCREEN_WIDTH)) {
            ball.pos.x = static_cast<float>(SCREEN_WIDTH) - ball.radius;
            ball.vel.x = -std::fabs(ball.vel.x);
        }

        // Top HUD boundary
        if (ball.pos.y - ball.radius <= static_cast<float>(HUD_HEIGHT)) {
            ball.pos.y = static_cast<float>(HUD_HEIGHT) + ball.radius;
            ball.vel.y = std::fabs(ball.vel.y);
        }

        // Gray cat paddle bounce
        if (ball.vel.y > 0.0f && CheckCollisionCircleRec(ball.pos, ball.radius, state.paddle.Rect())) {
            const float center = state.paddle.x + state.paddle.width * 0.5f;
            const float hitRatio = ClampFloat((ball.pos.x - center) / (state.paddle.width * 0.5f), -1.0f, 1.0f);
            const float bounceAngle = hitRatio * (62.0f * PI_F / 180.0f);

            ball.vel.x = std::sin(bounceAngle) * ball.speed;
            ball.vel.y = -std::cos(bounceAngle) * ball.speed;
            ball.pos.y = state.paddle.y - ball.radius - 0.5f;
            state.paddle.boopTimer = 0.16f;
        }

        HandleBrickCollisions(state);

        if (state.bricks.empty()) {
            if (state.levelIndex >= static_cast<int>(LEVELS.size()) - 1) {
                state.mode = GameMode::Victory;
                state.selectedLevelIndex = 0;
            } else {
                state.mode = GameMode::LevelClear;
            }
            return;
        }

        // Missed ball below bottom edge
        if (ball.pos.y - ball.radius > static_cast<float>(SCREEN_HEIGHT)) {
            state.lives -= 1;
            if (state.lives <= 0) {
                state.mode = GameMode::GameOver;
            } else {
                ResetPaddleAndBall(state);
                state.mode = GameMode::Ready;
            }
            return;
        }
    }
}

void DrawGrayCatPaddle(const GameState& state) {
    const Paddle& p = state.paddle;
    const float cx = p.x + p.width * 0.5f;
    const float boopOffset = (p.boopTimer > 0.0f)
        ? std::sin((p.boopTimer / 0.16f) * PI_F) * 3.0f
        : 0.0f;
    const float bodyY = p.y + boopOffset;

    const Color catGray = {143, 152, 168, 255};
    const Color catDarkGray = {98, 107, 122, 255};
    const Color catLightGray = {165, 174, 191, 255};
    const Color catPink = {242, 167, 184, 255};
    const Color eyeYellow = {249, 231, 159, 255};
    const Color pupilDark = {27, 31, 43, 255};
    const Color whiskerColor = {207, 214, 227, 255};

    // Gently wagging gray tail on the right side
    const float tailWag = std::sin(static_cast<float>(GetTime()) * 5.2f) * 6.0f;
    const Vector2 tailStart = {p.x + p.width - 5.0f, bodyY + p.height * 0.5f};
    const Vector2 tailMid = {p.x + p.width + 13.0f, bodyY + p.height * 0.2f + tailWag * 0.4f};
    const Vector2 tailTip = {p.x + p.width + 15.0f, bodyY - 9.0f + tailWag};
    DrawLineEx(tailStart, tailMid, 6.0f, catDarkGray);
    DrawLineEx(tailMid, tailTip, 5.0f, catGray);
    DrawCircleV(tailTip, 2.6f, catGray);

    // Paddle body (outline + fill + lighter belly patch)
    DrawRectangleRounded({p.x - 1.5f, bodyY - 1.5f, p.width + 3.0f, p.height + 3.0f}, 0.8f, 12, catDarkGray);
    DrawRectangleRounded({p.x, bodyY, p.width, p.height}, 0.8f, 12, catGray);
    DrawRectangleRounded({p.x + 8.0f, bodyY + 4.0f, std::max(18.0f, p.width - 16.0f), p.height - 10.0f}, 0.8f, 10, catLightGray);

    // Simple gray cat head centered on top of the paddle
    const float headRadius = 14.5f;
    const float headY = bodyY + 3.0f;
    const float earOffsetX = 10.5f;
    const float earBaseY = headY - 6.0f;
    const float earTipY = headY - 21.0f - boopOffset * 0.4f;

    // Left ear (outline + fill + pink inner)
    DrawTriangleSafe({cx - earOffsetX + 1.5f, earTipY - 1.5f}, {cx - earOffsetX - 6.0f, earBaseY + 1.0f}, {cx - earOffsetX + 9.0f, earBaseY - 1.0f}, catDarkGray);
    DrawTriangleSafe({cx - earOffsetX + 1.5f, earTipY}, {cx - earOffsetX - 4.5f, earBaseY}, {cx - earOffsetX + 7.5f, earBaseY - 1.5f}, catGray);
    DrawTriangleSafe({cx - earOffsetX + 1.5f, earTipY + 4.5f}, {cx - earOffsetX - 2.0f, earBaseY - 0.5f}, {cx - earOffsetX + 4.5f, earBaseY - 1.5f}, catPink);

    // Right ear (outline + fill + pink inner)
    DrawTriangleSafe({cx + earOffsetX - 1.5f, earTipY - 1.5f}, {cx + earOffsetX - 9.0f, earBaseY - 1.0f}, {cx + earOffsetX + 6.0f, earBaseY + 1.0f}, catDarkGray);
    DrawTriangleSafe({cx + earOffsetX - 1.5f, earTipY}, {cx + earOffsetX - 7.5f, earBaseY - 1.5f}, {cx + earOffsetX + 4.5f, earBaseY}, catGray);
    DrawTriangleSafe({cx + earOffsetX - 1.5f, earTipY + 4.5f}, {cx + earOffsetX - 4.5f, earBaseY - 1.5f}, {cx + earOffsetX + 2.0f, earBaseY - 0.5f}, catPink);

    // Head circle
    DrawCircleV({cx, headY}, headRadius + 1.5f, catDarkGray);
    DrawCircleV({cx, headY}, headRadius, catGray);

    // Eyes tracking the ball
    const float lookDx = ClampFloat((state.ball.pos.x - cx) / 220.0f, -1.5f, 1.5f);
    const float lookDy = ClampFloat((state.ball.pos.y - headY) / 220.0f, -1.5f, 1.5f);
    for (int side : {-1, 1}) {
        const float eyeX = cx + static_cast<float>(side) * 5.8f;
        const float eyeY = headY - 2.0f;
        DrawCircleV({eyeX, eyeY}, 3.2f, eyeYellow);
        DrawCircleV({eyeX + lookDx, eyeY + lookDy}, 1.7f, pupilDark);
    }

    // Little pink nose
    DrawTriangleSafe({cx, headY + 5.0f}, {cx - 2.5f, headY + 2.0f}, {cx + 2.5f, headY + 2.0f}, catPink);

    // Whiskers
    for (int side : {-1, 1}) {
        for (int offset : {-2, 1, 4}) {
            const float fSide = static_cast<float>(side);
            const float fOff = static_cast<float>(offset);
            DrawLineEx(
                {cx + fSide * 9.0f, headY + 2.0f + fOff * 0.6f},
                {cx + fSide * 20.0f, headY + 1.0f + fOff * 1.1f},
                1.2f,
                whiskerColor
            );
        }
    }

    // Tiny paws on the paddle edge
    for (float pawX : {p.x + 14.0f, p.x + p.width - 14.0f}) {
        DrawEllipse(static_cast<int>(pawX), static_cast<int>(bodyY + p.height - 2.0f), 7.5f, 5.0f, catDarkGray);
        DrawEllipse(static_cast<int>(pawX), static_cast<int>(bodyY + p.height - 2.0f), 6.5f, 4.0f, catLightGray);
    }
}

void DrawHud(const GameState& state) {
    const LevelConfig& cfg = LEVELS[state.levelIndex];
    DrawRectangle(0, 0, SCREEN_WIDTH, HUD_HEIGHT, {28, 33, 48, 255});
    DrawLine(0, HUD_HEIGHT, SCREEN_WIDTH, HUD_HEIGHT, {47, 55, 79, 255});

    DrawText("CAT BREAKOUT", 16, 16, 20, {255, 140, 105, 255});
    DrawText(TextFormat("Lv %d/5 (%s)", cfg.level, cfg.name), 196, 18, 16, {235, 240, 250, 255});
    DrawText(TextFormat("Score: %d", state.score), 430, 18, 16, {235, 240, 250, 255});
    DrawText(TextFormat("Lives: %d", state.lives), 555, 18, 16, {255, 107, 129, 255});
    DrawText("[P] Pause  [M] Menu", 650, 19, 14, {154, 165, 196, 255});
}

bool DrawButton(Rectangle rect, const char* label, bool highlighted) {
    const Vector2 mouse = GetMousePosition();
    const bool hovered = CheckCollisionPointRec(mouse, rect);
    Color bg = highlighted ? Color{255, 140, 105, 255} : Color{40, 47, 66, 255};
    if (hovered) {
        bg = highlighted ? Color{255, 159, 130, 255} : Color{56, 66, 92, 255};
    }

    DrawRectangleRounded(rect, 0.25f, 8, bg);
    const Color textColor = highlighted ? Color{22, 24, 34, 255} : Color{243, 245, 250, 255};
    const int textWidth = MeasureText(label, 18);
    DrawText(
        label,
        static_cast<int>(rect.x + (rect.width - static_cast<float>(textWidth)) * 0.5f),
        static_cast<int>(rect.y + (rect.height - 18.0f) * 0.5f),
        18,
        textColor
    );

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawOverlay(GameState& state) {
    if (state.mode == GameMode::Ready || state.mode == GameMode::Playing) {
        return;
    }

    DrawRectangle(0, HUD_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT - HUD_HEIGHT, {13, 16, 24, 195});

    const Rectangle card = {90.0f, 110.0f, 620.0f, 350.0f};
    DrawRectangleRounded({card.x - 2.0f, card.y - 2.0f, card.width + 4.0f, card.height + 4.0f}, 0.08f, 12, {47, 55, 79, 255});
    DrawRectangleRounded(card, 0.08f, 12, {31, 36, 51, 255});

    const LevelConfig& selectedCfg = LEVELS[state.selectedLevelIndex];
    const LevelConfig& activeCfg = LEVELS[state.levelIndex];

    const char* title = "Cat Breakout";
    std::string subtitle;
    std::string primaryText;
    bool showPicker = false;

    switch (state.mode) {
        case GameMode::Menu:
            title = "Cat Breakout";
            subtitle = std::string(selectedCfg.name) + " (" + selectedCfg.difficulty + "): " + selectedCfg.description;
            primaryText = "Start Level " + std::to_string(selectedCfg.level);
            showPicker = true;
            break;
        case GameMode::Paused:
            title = "Game Paused";
            subtitle = "Your gray cat is taking a quick catnap.";
            primaryText = "Resume";
            break;
        case GameMode::LevelClear: {
            const LevelConfig& nextCfg = LEVELS[state.levelIndex + 1];
            title = TextFormat("Level %d Cleared!", activeCfg.level);
            subtitle = std::string("Next: Level ") + std::to_string(nextCfg.level) + " - " + nextCfg.name + " (" + nextCfg.difficulty + ")";
            primaryText = "Start Level " + std::to_string(nextCfg.level);
            break;
        }
        case GameMode::Victory:
            title = "Purr-fect Victory!";
            subtitle = "You cleared all 5 difficulty levels! Score: " + std::to_string(state.score);
            primaryText = "Start Level " + std::to_string(selectedCfg.level);
            showPicker = true;
            break;
        case GameMode::GameOver:
            title = "Out of Lives!";
            subtitle = "Score: " + std::to_string(state.score) + " on Level " + std::to_string(activeCfg.level) + " (" + activeCfg.name + ")";
            primaryText = "Start Level " + std::to_string(selectedCfg.level);
            showPicker = true;
            break;
        default:
            break;
    }

    const int titleW = MeasureText(title, 30);
    DrawText(title, static_cast<int>(card.x + (card.width - static_cast<float>(titleW)) * 0.5f), static_cast<int>(card.y + 28.0f), 30, RAYWHITE);

    const int subW = MeasureText(subtitle.c_str(), 15);
    DrawText(subtitle.c_str(), static_cast<int>(card.x + (card.width - static_cast<float>(subW)) * 0.5f), static_cast<int>(card.y + 76.0f), 15, {170, 182, 212, 255});

    if (showPicker) {
        const char* pickPrompt = "Choose Difficulty (Keys 1-5 or Click):";
        const int pickW = MeasureText(pickPrompt, 15);
        DrawText(pickPrompt, static_cast<int>(card.x + (card.width - static_cast<float>(pickW)) * 0.5f), static_cast<int>(card.y + 122.0f), 15, {154, 165, 196, 255});

        const float btnW = 86.0f;
        const float btnGap = 10.0f;
        const float startX = card.x + (card.width - (5.0f * btnW + 4.0f * btnGap)) * 0.5f;
        const float btnY = card.y + 152.0f;

        for (int i = 0; i < 5; ++i) {
            const Rectangle lvlRect = {startX + static_cast<float>(i) * (btnW + btnGap), btnY, btnW, 56.0f};
            const bool isSelected = (i == state.selectedLevelIndex);
            const Vector2 mouse = GetMousePosition();
            const bool hovered = CheckCollisionPointRec(mouse, lvlRect);

            Color boxBg = isSelected ? Color{52, 63, 89, 255} : Color{38, 45, 63, 255};
            if (hovered) boxBg = Color{62, 74, 104, 255};
            Color border = isSelected ? Color{255, 140, 105, 255} : Color{57, 67, 92, 255};

            DrawRectangleRounded({lvlRect.x - 1.5f, lvlRect.y - 1.5f, lvlRect.width + 3.0f, lvlRect.height + 3.0f}, 0.2f, 8, border);
            DrawRectangleRounded(lvlRect, 0.2f, 8, boxBg);

            const char* lvLabel = TextFormat("Lv %d", i + 1);
            const char* diffLabel = LEVELS[i].difficulty;
            DrawText(lvLabel, static_cast<int>(lvlRect.x + (btnW - static_cast<float>(MeasureText(lvLabel, 17))) * 0.5f), static_cast<int>(lvlRect.y + 9.0f), 17, RAYWHITE);
            DrawText(diffLabel, static_cast<int>(lvlRect.x + (btnW - static_cast<float>(MeasureText(diffLabel, 13))) * 0.5f), static_cast<int>(lvlRect.y + 32.0f), 13, {154, 165, 196, 255});

            if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                state.selectedLevelIndex = i;
            }
        }
    }

    const Rectangle primaryBtn = {card.x + (card.width - 210.0f) * 0.5f, card.y + 238.0f, 210.0f, 44.0f};
    if (DrawButton(primaryBtn, primaryText.c_str(), true)) {
        if (state.mode == GameMode::Paused) {
            state.mode = GameMode::Playing;
        } else if (state.mode == GameMode::LevelClear) {
            StartLevel(state, state.levelIndex + 1, false);
        } else {
            StartLevel(state, state.selectedLevelIndex, true);
        }
    }

    const char* controls = "Move: Mouse / Arrows / A-D  |  Launch: Space  |  Pause: P  |  Levels: M";
    const int ctrlW = MeasureText(controls, 13);
    DrawText(controls, static_cast<int>(card.x + (card.width - static_cast<float>(ctrlW)) * 0.5f), static_cast<int>(card.y + 308.0f), 13, {154, 165, 196, 255});
}

void DrawGame(GameState& state) {
    BeginDrawing();
    ClearBackground({16, 20, 30, 255});

    // Subtle background dot grid
    for (int x = 24; x < SCREEN_WIDTH; x += 36) {
        for (int y = HUD_HEIGHT + 24; y < SCREEN_HEIGHT; y += 36) {
            DrawPixel(x, y, {255, 255, 255, 16});
        }
    }

    // Bricks
    for (const Brick& b : state.bricks) {
        const Color fill = (b.hitFlash > 0.0f) ? WHITE : b.color;
        DrawRectangleRounded(b.rect, 0.35f, 6, fill);
        DrawRectangleRounded({b.rect.x + 2.0f, b.rect.y + 2.0f, b.rect.width - 4.0f, 5.0f}, 0.5f, 4, {255, 255, 255, 55});

        // Multi-hit dots
        if (b.hp > 1) {
            for (int d = 0; d < b.hp; ++d) {
                const float dotX = b.rect.x + b.rect.width * 0.5f + (static_cast<float>(d) - static_cast<float>(b.hp - 1) * 0.5f) * 10.0f;
                const float dotY = b.rect.y + b.rect.height * 0.5f + 2.0f;
                DrawCircleV({dotX, dotY}, 2.4f, {15, 18, 28, 170});
            }
        }
    }

    // Gray cat paddle
    DrawGrayCatPaddle(state);

    // Yarn ball
    DrawCircleV(state.ball.pos, state.ball.radius + 4.0f, {255, 140, 105, 65});
    DrawCircleV(state.ball.pos, state.ball.radius, {255, 159, 130, 255});

    // Particles
    for (const Particle& p : state.particles) {
        const unsigned char alpha = static_cast<unsigned char>(ClampFloat(p.life / p.maxLife, 0.0f, 1.0f) * 255.0f);
        DrawCircleV(p.pos, p.size, {p.color.r, p.color.g, p.color.b, alpha});
    }

    if (state.mode == GameMode::Ready) {
        const char* msg = "Press SPACE or Click to Launch!";
        const int w = MeasureText(msg, 18);
        DrawText(msg, (SCREEN_WIDTH - w) / 2, SCREEN_HEIGHT - 102, 18, {243, 245, 250, 220});
    }

    DrawHud(state);
    DrawOverlay(state);

    EndDrawing();
}

} // namespace

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat Breakout - C++ Intro Class Project");
    SetTargetFPS(60);

    GameState state;
    state.bricks = CreateBricks(LEVELS[0]);
    ResetPaddleAndBall(state);

    while (!WindowShouldClose()) {
        const float dt = std::min(0.03f, GetFrameTime());
        UpdateGame(state, dt);
        DrawGame(state);
    }

    CloseWindow();
    return 0;
}
