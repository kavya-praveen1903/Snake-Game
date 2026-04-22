// "C:\raylib\w64devkit\bin\g++" game.cpp -std=c++17 -IC:\raylib\w64devkit\include -LC:\raylib\w64devkit\lib -lraylib -lopengl32 -lgdi32 -lwinmm -o game.exe

#include "raylib.h"
#include <deque>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <cmath>

struct Cell { int x, y; };
struct Fruit { Cell pos; Color color; int points; bool golden; };

const int GRID_W = 35;
const int GRID_H = 20;
const int CELL = 50;
const int SCREEN_W = GRID_W * CELL;
const int SCREEN_H = GRID_H * CELL;
const float FONT_SCALE = 1.4f;

enum GameState { MENU = 0, INSTRUCTIONS, GAME, GAME_OVER };
GameState currentState = MENU;

std::deque<Cell> snake;
Fruit fruit;
int dx = 1, dy = 0;
bool gameOver = false;
bool paused = false;
int score = 0;
double lastMoveTime = 0.0;
double moveInterval = 0.12; 

// Audio
Sound eatSnd = {0};
Sound overSnd = {0};
int highScore = 0;
Music bgm = {0};
bool haveEat = false, haveOver = false, haveBgm = false;

// Menu & UI
Rectangle btnPlay, btnInstr, btnQuit, btnBack;
int btnW = 420, btnH = 80;

// Fireflies
struct Firefly { Vector2 pos; Vector2 vel; float size; float phase; };
std::vector<Firefly> fireflies;

// Utilities
unsigned char clampu(float v){ if(v < 0.f) return 0; if(v > 255.f) return 255; return (unsigned char)(v + 0.5f); }
Color glow(Color base, float add){ return Color{clampu(base.r+add), clampu(base.g+add), clampu(base.b+add), base.a}; }
bool pointOnSnake(const std::deque<Cell>& s, const Cell &p){ for(auto &c: s) if(c.x==p.x && c.y==p.y) return true; return false; }

void InitFireflies(int count);
void UpdateFireflies(float dt);
void DrawFireflies();
void DrawMenuBackground();
void DrawLeafButton(Rectangle r, const char *text, bool hover);
void SpawnFruit();
void ResetGame();
bool SelfCollision(int nx, int ny);

void InitFireflies(int count){
    fireflies.clear();
    for(int i=0;i<count;i++){
        Firefly f;
        f.pos = {(float)GetRandomValue(0, SCREEN_W), (float)GetRandomValue(0, SCREEN_H)};
        f.vel = {(float)(GetRandomValue(-20,20)/60.0f), (float)(GetRandomValue(-12,12)/60.0f)};
        f.size = (float)GetRandomValue(2,6);
        f.phase = (float)GetRandomValue(0,359) * DEG2RAD;
        fireflies.push_back(f);
    }
}
void UpdateFireflies(float dt){
    for(auto &f: fireflies){
        f.pos.x += f.vel.x * dt * 60.0f;
        f.pos.y += f.vel.y * dt * 60.0f;
        f.phase += dt * 2.0f;
        if(f.pos.x < 0) f.pos.x = (float)SCREEN_W;
        if(f.pos.x > SCREEN_W) f.pos.x = 0;
        if(f.pos.y < 0) f.pos.y = (float)SCREEN_H;
        if(f.pos.y > SCREEN_H) f.pos.y = 0;
    }
}
void DrawFireflies(){
    for(auto &f: fireflies){
        float a = (sinf(f.phase) + 1.0f) * 0.5f;
        Color c = Fade(Color{200,240,120,255}, 0.7f * a);
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircle((int)f.pos.x, (int)f.pos.y, f.size + a*2.2f, c);
        EndBlendMode();
    }
}

void DrawMenuBackground(){
    for(int i=0;i<SCREEN_H;i+=6){
        float t = (float)i / (float)SCREEN_H;
        unsigned char r = (unsigned char)((1.0f-t)*10 + t*18);
        unsigned char g = (unsigned char)((1.0f-t)*6 + t*10);
        unsigned char b = (unsigned char)((1.0f-t)*18 + t*36);
        DrawRectangle(0, i, SCREEN_W, 6, Color{r,g,b,255});
    }
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircle(SCREEN_W*0.82f, SCREEN_H*0.14f, SCREEN_H*0.14f, Fade(Color{60,30,80,255}, 0.06f));
    EndBlendMode();

    Color tree = Color{6,8,10,255};
    for(int i=0;i<10;i++){
        int sx = (i*200 + 23) % SCREEN_W;
        int h = SCREEN_H/3 + (i%2 ? 10 : -10);
        DrawTriangle((Vector2){(float)sx, (float)SCREEN_H}, (Vector2){(float)(sx+60), (float)(SCREEN_H-h)}, (Vector2){(float)(sx+120), (float)SCREEN_H}, tree);
    }
}

void DrawLeafButton(Rectangle r, const char *text, bool hover){
    Color base = hover ? Color{40,160,60,255} : Color{24,120,48,255};
    Color rim  = hover ? Color{80,200,100,255} : Color{40,160,80,255};
    DrawRectangleRounded(r, 0.24f, 8, base);
    DrawRectangleRoundedLines(r, 0.24f, 8, rim);
    Vector2 p1 = { r.x + r.width - 8, r.y + r.height*0.5f - 6 };
    Vector2 p2 = { r.x + r.width + 18, r.y + r.height*0.5f };
    Vector2 p3 = { r.x + r.width - 8, r.y + r.height*0.5f + 6 };
    DrawTriangle(p1,p2,p3, base);
    DrawTriangleLines(p1,p2,p3, rim);
    int sz = (int)(30 * FONT_SCALE);
    int tw = MeasureText(text, sz);
    DrawText(text, (int)(r.x + r.width*0.5f - tw*0.5f), (int)(r.y + r.height*0.5f - sz*0.5f + 6), sz, WHITE);
}

void SpawnFruit(){
    int guard = 0;
    while(true){
        fruit.pos.x = GetRandomValue(0, GRID_W-1);
        fruit.pos.y = GetRandomValue(0, GRID_H-1);
        if(!pointOnSnake(snake, fruit.pos)){
            if(GetRandomValue(0,99) < 6){
                fruit.golden = true;
                fruit.points = 3;
                fruit.color = Color{240,200,60,255};
            } else {
                fruit.golden = false;
                fruit.points = 1;
                fruit.color = Color{200,30,40,255};
            }
            break;
        }
        if(++guard > 5000) break;
    }
}

void ResetGame(){
    snake.clear();
    int cx = GRID_W / 2;
    int cy = GRID_H / 2;
    snake.push_back({cx, cy});
    snake.push_back({cx - 1, cy});
    snake.push_back({cx - 2, cy});
    snake.push_back({cx - 3, cy});

    dx = 1;
    dy = 0;
    gameOver = false;
    paused = false;
    score = 0;
    moveInterval = 0.12;
    SpawnFruit();
    lastMoveTime = GetTime(); 
}

bool SelfCollision(int nx, int ny){
    for(size_t i=1;i<snake.size();++i){
        if(snake[i].x==nx && snake[i].y==ny) return true;
    }
    return false;
}

int main(){
    srand((unsigned)time(NULL));
    InitWindow(SCREEN_W, SCREEN_H, "Snake Game With CPP");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);
    InitAudioDevice();
    if(FileExists("eat.wav")) { eatSnd = LoadSound("eat.wav"); haveEat = true; }
    if(FileExists("over.wav")) { overSnd = LoadSound("over.wav"); haveOver = true; }
    if(FileExists("bgm.mp3")) { bgm = LoadMusicStream("bgm.mp3"); haveBgm = true; PlayMusicStream(bgm); SetMusicVolume(bgm, 0.45f); }

    btnW = (int)(SCREEN_W * 0.22f);
    btnH = (int)(SCREEN_H * 0.09f);
    btnPlay = Rectangle{ SCREEN_W*0.5f - btnW*0.5f, SCREEN_H*0.52f - btnH - 12, (float)btnW, (float)btnH };
    btnInstr = Rectangle{ SCREEN_W*0.5f - btnW*0.5f, SCREEN_H*0.52f + 4, (float)btnW, (float)btnH };
    btnQuit = Rectangle{ SCREEN_W*0.5f - btnW*0.5f, SCREEN_H*0.52f + btnH + 20, (float)btnW, (float)btnH };
    btnBack = Rectangle{ SCREEN_W*0.5f - btnW*0.5f, SCREEN_H*0.78f, (float)btnW, (float)btnH };

    InitFireflies(90);
    ResetGame();

    while(!WindowShouldClose()){
    float dt = GetFrameTime();
    Vector2 mp = GetMousePosition();

    if(haveBgm) UpdateMusicStream(bgm);

    // ESC returns to menu from instructions
    if(currentState == INSTRUCTIONS && IsKeyPressed(KEY_ESCAPE)){
        currentState = MENU;
    }

    // ================== MENU ==================
    if(currentState == MENU){
        UpdateFireflies(dt); 

        bool hoverPlay  = CheckCollisionPointRec(mp, btnPlay);
        bool hoverInstr = CheckCollisionPointRec(mp, btnInstr);
        bool hoverQuit  = CheckCollisionPointRec(mp, btnQuit);

        if(IsKeyPressed(KEY_A) || IsKeyPressed(KEY_ENTER)) { currentState = GAME; ResetGame(); }
        if(IsMouseButtonPressed(MOUSE_LEFT_BUTTON)){
            if(hoverPlay) currentState = GAME, ResetGame();
            else if(hoverInstr) currentState = INSTRUCTIONS;
            else if(hoverQuit) break;
        }

        BeginDrawing();
        ClearBackground(BLACK);
        DrawMenuBackground();
        DrawFireflies();

        // Draw title
        std::string title = "SNAKE GAME";
        int titleSize = (int)(SCREEN_W * 0.035f * FONT_SCALE); 
        int tw = MeasureText(title.c_str(), titleSize);
        int x = SCREEN_W/2 - tw/2;
int y = SCREEN_H/5;

DrawText(title.c_str(), x+3, y+3, titleSize, BLACK); // shadow
DrawText(title.c_str(), x, y, titleSize, WHITE);

        DrawLeafButton(btnPlay,  "PLAY", hoverPlay);
        DrawLeafButton(btnInstr, "INSTRUCTIONS", hoverInstr);
        DrawLeafButton(btnQuit,  "QUIT", hoverQuit);

        EndDrawing();
        continue;
    }

    // ================== INSTRUCTIONS ==================
    else if(currentState == INSTRUCTIONS){
        UpdateFireflies(dt);
        BeginDrawing();
        ClearBackground(Color{10,6,18,255});
        DrawFireflies();

        std::string title = "INSTRUCTIONS";
    int titleSize = (int)(SCREEN_W * 0.03f * FONT_SCALE); 
    int tw = MeasureText(title.c_str(), titleSize);
    DrawText(title.c_str(), SCREEN_W/2 - tw/2, SCREEN_H/6, titleSize, WHITE);

       
        const char* instructions[] = {
            "Use ARROW KEYS to move the snake",
            "P = Pause, R = Restart, Esc = Menu",
            "Eat fruits for points. Golden = 3 pts",
            "Avoid walls or your own body!"
        };
        int numLines = 4;
        int lineSize = (int)(SCREEN_W * 0.018f * FONT_SCALE);
        int y = SCREEN_H / 6 + 120;
        int gap = 60;

        for(int i = 0; i < numLines; ++i){
            int w = MeasureText(instructions[i], lineSize);
            DrawText(instructions[i], SCREEN_W/2 - w/2, y, lineSize, GRAY);
            y += gap;
        }

        // Hint
        const char* hint = "Press ESC to return to Menu";
        int hintSize = (int)(22*FONT_SCALE);
        int hw = MeasureText(hint, hintSize);
        DrawText(hint, SCREEN_W/2 - hw/2, SCREEN_H - 50, hintSize, Fade(WHITE,0.8f));

        EndDrawing();
        continue;
    }

        // ================= GAME =================
        if(currentState == GAME){
            if(!gameOver && !paused){
                if(IsKeyPressed(KEY_RIGHT) && dx != -1){ dx = 1; dy = 0; }
                if(IsKeyPressed(KEY_LEFT) && dx != 1){ dx = -1; dy = 0; }
                if(IsKeyPressed(KEY_UP) && dy != 1){ dx = 0; dy = -1; }
                if(IsKeyPressed(KEY_DOWN) && dy != -1){ dx = 0; dy = 1; }

                if(GetTime() - lastMoveTime > moveInterval){
                    lastMoveTime = GetTime();
                    int nx = snake.front().x + dx;
                    int ny = snake.front().y + dy;
                    if(nx < 0 || ny < 0 || nx >= GRID_W || ny >= GRID_H || SelfCollision(nx, ny)){
                        if(score > highScore) highScore = score;
                        gameOver = true;
                        currentState = GAME_OVER;
                        if(haveOver) PlaySound(overSnd);
                        if(haveBgm) StopMusicStream(bgm);
                    } else {
                        snake.push_front({nx, ny});
                        if(nx == fruit.pos.x && ny == fruit.pos.y){
                            score += fruit.points;
                            if(haveEat) PlaySound(eatSnd);
                            SpawnFruit();
                            moveInterval = fmax(moveInterval - 0.003, 0.03);
                        } else snake.pop_back();
                    }
                }
            }

            if(IsKeyPressed(KEY_P)) paused = !paused;
            if(IsKeyPressed(KEY_R)) ResetGame();
            if(IsKeyPressed(KEY_ESCAPE)) currentState = MENU;

            BeginDrawing();
            ClearBackground(Color{20,0,40,255});
            for(int y=0;y<GRID_H;y++)
                for(int x=0;x<GRID_W;x++)
                    DrawRectangle(x*CELL, y*CELL, CELL-1, CELL-1, Color{12,18,24,200});

            float pulse = (sinf(GetTime()*3.0f)+1.0f)*0.5f;
            Color fg = glow(fruit.color, fruit.golden?160*pulse:100*pulse);
            DrawCircle(fruit.pos.x*CELL + CELL/2, fruit.pos.y*CELL + CELL/2, CELL*0.42f, fg);

            for(size_t i=0;i<snake.size();++i){
                Cell s = snake[i];
                bool head = (i==0);
                Color base = head?Color{160,255,190,255}:Color{70,200,150,255};
                Color sc = glow(base, head?180:90);
                DrawCircle(s.x*CELL + CELL/2, s.y*CELL + CELL/2, CELL*0.42f, sc);
                if(head){
                    float ex = CELL*0.14f, ey = CELL*0.12f, er = CELL*0.06f;
                    DrawCircle(s.x*CELL + CELL/2 - ex, s.y*CELL + CELL/2 - ey, er, BLACK);
                    DrawCircle(s.x*CELL + CELL/2 + ex, s.y*CELL + CELL/2 - ey, er, BLACK);
                }
            }

            DrawText(TextFormat("Score: %i", score), 8, 8, (int)(36 * FONT_SCALE), WHITE);
            DrawText("P : Pause  R : Restart  Esc : Menu", 7, SCREEN_H - (int)(25 * FONT_SCALE), (int)(19 * FONT_SCALE), Fade(GRAY, 0.9f));
            if(paused) DrawText("PAUSED", SCREEN_W/2 - 120, SCREEN_H/2 - 30, (int)(64 * FONT_SCALE), YELLOW);
            EndDrawing();
            continue;
        }

        // ================= GAME OVER =================
        if(currentState == GAME_OVER){
            if(IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)){
                ResetGame();
                currentState = GAME;
                if(haveBgm){ PlayMusicStream(bgm); SetMusicVolume(bgm,0.45f); }
            }
            if(IsKeyPressed(KEY_ESCAPE)){
                currentState = MENU;
                if(haveBgm){ PlayMusicStream(bgm); SetMusicVolume(bgm,0.45f); }
            }
            BeginDrawing();
            ClearBackground(Color{10,6,18,255});
            int titleSz = (int)(100 * FONT_SCALE);
           DrawText("GAME OVER",
         SCREEN_W/2 - MeasureText("GAME OVER", titleSz)/2,
         SCREEN_H/2 - 120,
         titleSz,
         RED);

// SCORE
char scoreText[50];
sprintf(scoreText, "Score: %d", score);
DrawText(scoreText,
         SCREEN_W/2 - 110,
         SCREEN_H/2 + 30,
         (int)(32 * FONT_SCALE),
         WHITE);

// HIGH SCORE
char hsText[50];
sprintf(hsText, "High Score: %d", highScore);
DrawText(hsText,
         SCREEN_W/2 - 170,
         SCREEN_H/2 + 70,
         (int)(32 * FONT_SCALE),
         GOLD);


// EXISTING TEXT (UNCHANGED STYLE)
DrawText("Press ENTER or R to restart",
         SCREEN_W/2 - 340,
         SCREEN_H/2 + 120,
         (int)(32 * FONT_SCALE),
         WHITE);

DrawText("Press ESC to go Menu",
         SCREEN_W/2 - 230,
         SCREEN_H/2 + 170,
         (int)(28 * FONT_SCALE),
         Fade(GRAY, 0.9f));
            EndDrawing();
            continue;
        }
    }

    if(haveEat) UnloadSound(eatSnd);
    if(haveOver) UnloadSound(overSnd);
    if(haveBgm){ StopMusicStream(bgm); UnloadMusicStream(bgm); }
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
