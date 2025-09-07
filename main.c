#include "raylib.h"
#include <stdio.h>

// screen resolution
#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 400


#define DINO_SIZE 40
#define GROUND_LEVEL (SCREEN_HEIGHT - 50)


#define JUMP_VELOCITY -15
#define GRAVITY 1


int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "DINO by ad3us");
    SetTargetFPS(60);
    
    // dinos pos and vel
    Rectangle dino = {50, GROUND_LEVEL - DINO_SIZE, DINO_SIZE, DINO_SIZE};
    float velocityY = 0;
    bool isJumping = false;


    while (!WindowShouldClose()) {
        // updating game logic
        if (IsKeyPressed(KEY_SPACE) && !isJumping) {
            velocityY = JUMP_VELOCITY; // starts jumping
            isJumping = true;
        }

        //applying gravity
        velocityY += GRAVITY;
        dino.y += velocityY;

        //if dino landing on the ground
        if (dino.y >= GROUND_LEVEL - DINO_SIZE) {
            dino.y = GROUND_LEVEL - DINO_SIZE;
            velocityY = 0;
            isJumping = false;
        }



        BeginDrawing();
        ClearBackground(RAYWHITE);
        
        //ground
        DrawRectangle(0, GROUND_LEVEL, SCREEN_WIDTH, SCREEN_HEIGHT - GROUND_LEVEL, LIGHTGRAY);

        // dino itself
        DrawRectangleRec(dino, GREEN);

        EndDrawing();
    }

    CloseWindow();
    return 0;

}

