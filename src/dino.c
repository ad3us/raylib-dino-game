#include "raylib.h"
#include <stdlib.h>   // rand, srand
#include <time.h>     // time (seed the RNG)
#include <stdio.h>    // sprintf

/* ============================================================
 *  Chrome Dino clone  -  by ad3us
 *  Build:  gcc dino.c -o dino -lraylib -lm -lpthread -ldl -lrt -lX11
 * ============================================================ */

/* ---------- Configuration ---------- */
#define SCREEN_WIDTH   800
#define SCREEN_HEIGHT  400
#define GROUND_LEVEL   (SCREEN_HEIGHT - 50)

#define DINO_X            50
#define DINO_WIDTH        40
#define DINO_HEIGHT       40
#define DINO_DUCK_HEIGHT  22       // shorter hitbox while ducking

#define JUMP_VELOCITY  -15.0f
#define GRAVITY          1.0f

#define MAX_OBSTACLES     8        // pool size for active cacti
#define BASE_SPEED         6.0f    // starting scroll speed
#define MAX_SPEED         16.0f    // difficulty cap

#define CYCLE_SCORE      500       // flip day/night target every 500 points
#define NIGHT_FADE_SPEED   0.5f    // how fast day<->night blends (per second)

#define MAX_COINS         6        // pool size for active coins
#define COIN_RADIUS       10.0f    // coin circle radius
#define EXTRA_LIFE_COST   50       // coins needed to buy a revive in the shop

/* ---------- Types ---------- */
// The whole game flow is driven by this single state enum.
// MENU -> PLAYING -> GAME_OVER -> (restart) PLAYING ...
typedef enum { STATE_MENU, STATE_PLAYING, STATE_GAME_OVER } GameScreen;

typedef struct {
    Rectangle rect;      // position + current hitbox
    float velocityY;
    bool  isJumping;
    bool  isDucking;
} Dino;

typedef struct {
    Rectangle rect;
    bool active;
} Obstacle;

// Coins mirror Obstacles, but use a circle (center + radius) instead of a rect.
typedef struct {
    Vector2 center;
    float   radius;
    bool    active;
} Coin;

typedef struct {
    Dino       dino;
    Obstacle   obstacles[MAX_OBSTACLES];
    Coin       coins[MAX_COINS];
    float      speed;          // current scroll speed
    float      spawnTimer;     // time since last obstacle spawn
    float      spawnInterval;  // seconds until next obstacle spawn
    float      coinTimer;      // time since last coin spawn
    float      coinInterval;   // seconds until next coin spawn
    int        score;          // +1 every frame while playing (resets each run)
    int        wallet;         // coins collected; persists across runs (the shop currency)
    /* Day/Night is now a smooth blend rather than an on/off flag:
     *   nightAmount   = current blend, 0.0 = full day, 1.0 = full night
     *   nightTarget   = where we're heading (0 or 1); flips at score milestones
     * Each frame nightAmount eases toward nightTarget, and colors are lerped
     * by that amount, so the sky fades gradually instead of snapping. */
    float      nightAmount;
    float      nightTarget;
    bool       shopMessage;    // true once the player tried to buy (drives the feedback line)
    bool       shopSuccess;    // result of that last attempt (enough coins or not)
    GameScreen state;
} Game;

/* ---------- Helpers ---------- */

// Random float in [min, max].
static float RandFloat(float min, float max)
{
    return min + ((float)rand() / (float)RAND_MAX) * (max - min);
}

/* Note: color interpolation uses raylib's built-in ColorLerp(a, b, factor),
 * which blends channel-by-channel: result = a + (b - a) * factor, with factor
 * clamped to [0, 1]. We call it directly in DrawGame — no custom helper needed. */

/* Reset only the per-run state (dino, obstacles, coins on screen, score, speed,
 * day/night). The wallet is intentionally NOT touched here so collected coins
 * carry across deaths and can be spent in the shop. */
static void InitGame(Game *g)
{
    g->dino.rect      = (Rectangle){ DINO_X, GROUND_LEVEL - DINO_HEIGHT,
                                     DINO_WIDTH, DINO_HEIGHT };
    g->dino.velocityY = 0.0f;
    g->dino.isJumping = false;
    g->dino.isDucking = false;

    for (int i = 0; i < MAX_OBSTACLES; i++)
        g->obstacles[i].active = false;
    for (int i = 0; i < MAX_COINS; i++)
        g->coins[i].active = false;

    g->speed         = BASE_SPEED;
    g->spawnTimer    = 0.0f;
    g->spawnInterval = RandFloat(0.9f, 1.6f);
    g->coinTimer     = 0.0f;
    g->coinInterval  = RandFloat(1.2f, 2.5f);
    g->score         = 0;          // score always resets on (re)start
    g->nightAmount   = 0.0f;       // every run begins in full day
    g->nightTarget   = 0.0f;
    g->shopMessage   = false;
    g->shopSuccess   = false;
    g->state         = STATE_PLAYING;
}

/* Revive: continue the CURRENT run after buying an extra life. Unlike InitGame
 * this keeps score, wallet, and the day/night blend intact — we only clear the
 * hazards near the dino and reset its position so the player isn't dropped
 * straight back onto the cactus that killed them. */
static void ReviveGame(Game *g)
{
    g->dino.rect      = (Rectangle){ DINO_X, GROUND_LEVEL - DINO_HEIGHT,
                                     DINO_WIDTH, DINO_HEIGHT };
    g->dino.velocityY = 0.0f;
    g->dino.isJumping = false;
    g->dino.isDucking = false;

    for (int i = 0; i < MAX_OBSTACLES; i++)
        g->obstacles[i].active = false;   // clear the screen so revive is fair

    g->spawnTimer  = 0.0f;
    g->shopMessage = false;
    g->state       = STATE_PLAYING;
}

// Spawn a coin in the first free slot, hovering somewhere above the ground.
static void SpawnCoin(Game *g)
{
    for (int i = 0; i < MAX_COINS; i++) {
        if (!g->coins[i].active) {
            // Height range spans low (grab while running) to high (grab mid-jump).
            float y = RandFloat(GROUND_LEVEL - 130.0f, GROUND_LEVEL - 45.0f);
            g->coins[i].center = (Vector2){ SCREEN_WIDTH, y };
            g->coins[i].radius = COIN_RADIUS;
            g->coins[i].active = true;
            return;
        }
    }
}

// Spawn a cactus in the first free pool slot, with randomized size.
static void SpawnObstacle(Game *g)
{
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        if (!g->obstacles[i].active) {
            float w = RandFloat(18.0f, 34.0f);
            float h = RandFloat(30.0f, 60.0f);
            g->obstacles[i].rect   = (Rectangle){ SCREEN_WIDTH, GROUND_LEVEL - h, w, h };
            g->obstacles[i].active = true;
            return;
        }
    }
}

/* ---------- Update ---------- */

static void UpdatePlaying(Game *g)
{
    float dt = GetFrameTime();
    Dino *d  = &g->dino;

    /* --- Ducking: only meaningful while grounded --- */
    bool wantDuck = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);
    if (wantDuck && !d->isJumping) {
        if (!d->isDucking) {
            d->isDucking   = true;
            d->rect.height = DINO_DUCK_HEIGHT;
        }
    } else if (d->isDucking) {
        d->isDucking   = false;
        d->rect.height = DINO_HEIGHT;
    }
    // Keep the dino sitting on the ground (height may have changed).
    if (!d->isJumping)
        d->rect.y = GROUND_LEVEL - d->rect.height;

    /* --- Jump --- */
    if ((IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP)) && !d->isJumping) {
        d->velocityY  = JUMP_VELOCITY;
        d->isJumping  = true;
        // Can't duck mid-jump; restore full height.
        d->isDucking  = false;
        d->rect.height = DINO_HEIGHT;
    }

    /* --- Gravity / vertical motion --- */
    d->velocityY += GRAVITY;
    d->rect.y    += d->velocityY;
    if (d->rect.y >= GROUND_LEVEL - d->rect.height) {
        d->rect.y     = GROUND_LEVEL - d->rect.height;
        d->velocityY  = 0.0f;
        d->isJumping  = false;
    }

    /* --- Spawn obstacles on a randomized timer --- */
    g->spawnTimer += dt;
    if (g->spawnTimer >= g->spawnInterval) {
        SpawnObstacle(g);
        g->spawnTimer    = 0.0f;
        g->spawnInterval = RandFloat(0.8f, 1.6f);
    }

    /* --- Move obstacles + collision --- */
    for (int i = 0; i < MAX_OBSTACLES; i++) {
        if (!g->obstacles[i].active) continue;

        g->obstacles[i].rect.x -= g->speed;

        // Off screen -> free the slot.
        if (g->obstacles[i].rect.x + g->obstacles[i].rect.width < 0) {
            g->obstacles[i].active = false;
            continue;
        }

        // AABB collision (raylib helper does exactly this test).
        if (CheckCollisionRecs(d->rect, g->obstacles[i].rect)) {
            g->state = STATE_GAME_OVER;
            return;
        }
    }

    /* --- Spawn coins on their own randomized timer --- */
    g->coinTimer += dt;
    if (g->coinTimer >= g->coinInterval) {
        SpawnCoin(g);
        g->coinTimer    = 0.0f;
        g->coinInterval = RandFloat(1.2f, 2.5f);
    }

    /* --- Move coins + collection ---
     * Coins scroll left at the same speed as obstacles. Collection uses a
     * circle-vs-rectangle overlap test against the dino's hitbox. */
    for (int i = 0; i < MAX_COINS; i++) {
        if (!g->coins[i].active) continue;

        g->coins[i].center.x -= g->speed;

        // Off screen -> free the slot.
        if (g->coins[i].center.x + g->coins[i].radius < 0) {
            g->coins[i].active = false;
            continue;
        }

        // Collected: bank it in the wallet and remove it.
        if (CheckCollisionCircleRec(g->coins[i].center, g->coins[i].radius, d->rect)) {
            g->wallet += 1;
            g->coins[i].active = false;
        }
    }

    /* --- Score: +1 every frame while playing --- */
    g->score += 1;

    /* --- Day/Night target ---
     * Every CYCLE_SCORE points we flip the TARGET between day (0) and night (1).
     * We don't change colors here directly — we just set the destination. The
     * actual blend is eased toward this target below, giving a smooth fade. */
    if (g->score % CYCLE_SCORE == 0)
        g->nightTarget = (g->nightTarget > 0.5f) ? 0.0f : 1.0f;

    /* Ease nightAmount toward nightTarget by a fixed step per second. Moving a
     * little each frame (dt-scaled) is what stretches the switch over ~2s
     * instead of snapping instantly. */
    if (g->nightAmount < g->nightTarget) {
        g->nightAmount += NIGHT_FADE_SPEED * dt;
        if (g->nightAmount > g->nightTarget) g->nightAmount = g->nightTarget;
    } else if (g->nightAmount > g->nightTarget) {
        g->nightAmount -= NIGHT_FADE_SPEED * dt;
        if (g->nightAmount < g->nightTarget) g->nightAmount = g->nightTarget;
    }

    // Speed ramps up with score, capped so it stays playable.
    g->speed = BASE_SPEED + (float)g->score / 600.0f;
    if (g->speed > MAX_SPEED) g->speed = MAX_SPEED;
}

/* ---------- Draw ---------- */

static void DrawGame(const Game *g)
{
    /* --- Build the palette by lerping each color from its day value to its
     * night value using g->nightAmount (0 = day, 1 = night). Because the amount
     * moves gradually, every color slides smoothly between the two extremes.
     * The dino/cactus/coin stay on saturated colors at both ends so they remain
     * clearly visible mid-transition. */
    float t = g->nightAmount;
    Color bgColor     = ColorLerp(RAYWHITE,  (Color){ 20, 20, 45, 255 }, t);
    Color groundColor = ColorLerp(LIGHTGRAY, (Color){ 40, 40, 70, 255 }, t);
    Color dinoColor   = ColorLerp(GREEN,     LIME,     t);   // brightens toward night
    Color textColor   = ColorLerp(DARKGRAY,  RAYWHITE, t);   // dark by day, white by night
    Color cactusColor = ColorLerp(DARKGREEN, GREEN,    t);
    Color coinColor   = GOLD;                                // gold reads on both backgrounds

    BeginDrawing();
    ClearBackground(bgColor);

    // Ground
    DrawRectangle(0, GROUND_LEVEL, SCREEN_WIDTH, SCREEN_HEIGHT - GROUND_LEVEL, groundColor);

    // Obstacles
    for (int i = 0; i < MAX_OBSTACLES; i++)
        if (g->obstacles[i].active)
            DrawRectangleRec(g->obstacles[i].rect, cactusColor);

    // Coins
    for (int i = 0; i < MAX_COINS; i++)
        if (g->coins[i].active)
            DrawCircleV(g->coins[i].center, g->coins[i].radius, coinColor);

    // Dino
    DrawRectangleRec(g->dino.rect, dinoColor);

    // Score (top-right) + coin wallet just below it
    char buf[32];
    sprintf(buf, "%05d", g->score);
    DrawText(buf, SCREEN_WIDTH - 90, 20, 24, textColor);
    sprintf(buf, "Coins: %d", g->wallet);
    DrawText(buf, SCREEN_WIDTH - 130, 50, 20, coinColor);

    /* --- Menu overlay --- */
    if (g->state == STATE_MENU) {
        const char *title = "DINO";
        const char *hint  = "Press SPACE to Start";
        int tw = MeasureText(title, 50);
        int hw = MeasureText(hint, 24);
        DrawText(title, (SCREEN_WIDTH - tw) / 2, SCREEN_HEIGHT / 2 - 70, 50, textColor);
        DrawText(hint,  (SCREEN_WIDTH - hw) / 2, SCREEN_HEIGHT / 2,      24, textColor);
    }

    /* --- Game Over overlay (also hosts the shop) --- */
    if (g->state == STATE_GAME_OVER) {
        const char *over = "GAME OVER";
        const char *hint = "Press ENTER or SPACE to restart";
        char shopLine[64];
        sprintf(shopLine, "Press 'B' to Buy an Extra Life (Cost: %d Coins)", EXTRA_LIFE_COST);

        int ow = MeasureText(over, 40);
        int hw = MeasureText(hint, 20);
        int sw = MeasureText(shopLine, 20);
        DrawText(over, (SCREEN_WIDTH - ow) / 2, SCREEN_HEIGHT / 2 - 70, 40, RED);
        DrawText(hint, (SCREEN_WIDTH - hw) / 2, SCREEN_HEIGHT / 2 - 15, 20, textColor);
        DrawText(shopLine, (SCREEN_WIDTH - sw) / 2, SCREEN_HEIGHT / 2 + 15, 20, GOLD);

        // Feedback after a purchase attempt: green success / red failure.
        if (g->shopMessage) {
            const char *msg = g->shopSuccess ? "Life purchased!" : "Not enough coins!";
            Color mc = g->shopSuccess ? GREEN : RED;
            int mw = MeasureText(msg, 20);
            DrawText(msg, (SCREEN_WIDTH - mw) / 2, SCREEN_HEIGHT / 2 + 45, 20, mc);
        }
    }

    EndDrawing();
}

/* ---------- Entry point ---------- */

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "DINO by ad3us");
    SetTargetFPS(60);
    srand((unsigned int)time(NULL));

    Game game;
    InitGame(&game);
    game.wallet = 0;           // wallet lives for the whole session; init once here
    game.state  = STATE_MENU;  // begin on the menu, not immediately playing

    while (!WindowShouldClose()) {
        switch (game.state) {
            case STATE_MENU:
                // Only start the game logic once SPACE is pressed.
                if (IsKeyPressed(KEY_SPACE)) {
                    InitGame(&game);   // fresh run: resets score, obstacles, state -> PLAYING
                }
                break;
            case STATE_PLAYING:
                UpdatePlaying(&game);
                break;
            case STATE_GAME_OVER:
                // Restart from scratch (score back to 0, wallet kept).
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                    InitGame(&game);   // restart -> PLAYING
                }
                /* Shop: buy an extra life with 'B'. If the wallet can afford it,
                 * deduct the cost and revive (continue the same run). Otherwise
                 * flag a failure so the overlay shows "Not enough coins!". */
                else if (IsKeyPressed(KEY_B)) {
                    if (game.wallet >= EXTRA_LIFE_COST) {
                        game.wallet     -= EXTRA_LIFE_COST;
                        game.shopSuccess = true;
                        ReviveGame(&game);   // keeps score/wallet/night, -> PLAYING
                    } else {
                        game.shopSuccess = false;
                        game.shopMessage = true;  // show the failure message
                    }
                }
                break;
        }
        DrawGame(&game);
    }

    CloseWindow();
    return 0;
}

