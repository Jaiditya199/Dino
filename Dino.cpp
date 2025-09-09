// dino.cpp
// Simple Chrome-dino-like game using SDL2 + SDL2_ttf
// Compile with: g++ -std=c++17 dino.cpp -lSDL2 -lSDL2_ttf -O2 -o dino

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <ctime>

const int WINDOW_W = 1000;
const int WINDOW_H = 300;

struct Rect {
    float x, y, w, h;
    Rect(float _x=0, float _y=0, float _w=0, float _h=0):x(_x),y(_y),w(_w),h(_h){}
};

bool rectsIntersect(const Rect &a, const Rect &b){
    return !(a.x + a.w < b.x || b.x + b.w < a.x || a.y + a.h < b.y || b.y + b.h < a.y);
}

std::mt19937 rng((unsigned)time(nullptr));

struct Obstacle {
    Rect r;
    float speed;
    bool passed = false;
    Obstacle(float x, float y, float w, float h, float sp): r(x,y,w,h), speed(sp) {}
    void update(float dt){ r.x -= speed * dt; }
};

class Game {
public:
    Game();
    ~Game();
    bool init();
    void run();

private:
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    TTF_Font* font = nullptr;
    bool running = false;

    // Dino properties
    Rect dino;
    float vy = 0.0f; // vertical velocity
    bool onGround = true;
    bool ducking = false;

    // Ground
    float groundY;

    // Obstacles
    std::vector<Obstacle> obstacles;
    float obstacleTimer = 0;
    float obstacleInterval = 1.4f; // seconds initial
    float gameSpeed = 260.0f; // base pixels/sec
    float spawnSpeedVariance = 80.0f;

    // Score
    int score = 0;
    float scoreTimer = 0;

    // Game state
    bool gameOver = false;

    // Random helpers
    float randFloat(float a, float b){
        std::uniform_real_distribution<float> d(a,b);
        return d(rng);
    }

    void reset();
    void update(float dt);
    void render();
    void spawnObstacle();
    void handleEvent(const SDL_Event &e);
    void drawRect(const Rect &r);
    void drawText(const std::string &txt, int x, int y);
};

Game::Game(){
    groundY = WINDOW_H - 50;
    dino = Rect(80, groundY - 40, 44, 40); // starting dino
}

Game::~Game(){
    if(font) TTF_CloseFont(font);
    if(ren) SDL_DestroyRenderer(ren);
    if(win) SDL_DestroyWindow(win);
    TTF_Quit();
    SDL_Quit();
}

bool Game::init(){
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0){
        std::cerr << "SDL_Init error: " << SDL_GetError() << "\n";
        return false;
    }
    if(TTF_Init() != 0){
        std::cerr << "TTF_Init error: " << TTF_GetError() << "\n";
        return false;
    }

    win = SDL_CreateWindow("Dino", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_W, WINDOW_H, SDL_WINDOW_SHOWN);
    if(!win){ std::cerr << "CreateWindow failed: " << SDL_GetError() << "\n"; return false; }

    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if(!ren){ std::cerr << "CreateRenderer failed: " << SDL_GetError() << "\n"; return false; }

    // Load font - expects a file named "OpenSans-Regular.ttf" in current directory (or change name below)
    const char* fontPath = "OpenSans-Regular.ttf";
    font = TTF_OpenFont(fontPath, 18);
    if(!font){
        std::cerr << "Failed to open font '" << fontPath << "'. Put a .ttf file with this name in the working dir.\n";
        std::cerr << "TTF_Error: " << TTF_GetError() << "\n";
        // Not fatal: we'll continue but score text won't render
    }

    running = true;
    reset();
    return true;
}

void Game::reset(){
    obstacles.clear();
    obstacleTimer = 0;
    obstacleInterval = 1.4f;
    gameSpeed = 260.0f;
    spawnSpeedVariance = 60.0f;
    score = 0;
    scoreTimer = 0;
    vy = 0;
    onGround = true;
    ducking = false;
    dino.x = 80;
    dino.w = 44;
    dino.h = 40;
    dino.y = groundY - dino.h;
    gameOver = false;
}

void Game::spawnObstacle(){
    // Two types: small cactus (short) and tall cactus (taller) and occasional flying ptero
    float type = randFloat(0.0f, 1.0f);
    if(type < 0.75f){
        // cactus
        float h = (randFloat(0.0f,1.0f) < 0.6f) ? 28.0f : 44.0f;
        float w = (h < 30) ? 18.0f : 28.0f;
        float x = WINDOW_W + 30.0f;
        float y = groundY - h;
        float speed = gameSpeed + randFloat(-spawnSpeedVariance, spawnSpeedVariance);
        obstacles.emplace_back(x,y,w,h,speed);
    } else {
        // flying ptero
        float h = 24.0f, w = 36.0f;
        float x = WINDOW_W + 30.0f;
        // choose flying height (above ground)
        float y = groundY - dino.h - randFloat(40.0f, 100.0f);
        float speed = gameSpeed + 30.0f + randFloat(-spawnSpeedVariance, spawnSpeedVariance);
        obstacles.emplace_back(x,y,w,h,speed);
    }
}

void Game::handleEvent(const SDL_Event &e){
    if(e.type == SDL_QUIT) running = false;
    if(e.type == SDL_KEYDOWN && e.key.repeat == 0){
        if(!gameOver){
            if(e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_UP){
                if(onGround){
                    vy = -540.0f; // jump impulse (px/sec)
                    onGround = false;
                    ducking = false;
                }
            } else if(e.key.keysym.sym == SDLK_DOWN){
                if(onGround){
                    ducking = true;
                    dino.h = 26;
                    dino.y = groundY - dino.h;
                }
            }
        } else {
            // gameOver: press R to restart or Space to restart
            if(e.key.keysym.sym == SDLK_r || e.key.keysym.sym == SDLK_SPACE){
                reset();
            }
        }
    }
    if(e.type == SDL_KEYUP && e.key.repeat == 0){
        if(e.key.keysym.sym == SDLK_DOWN){
            // release duck
            ducking = false;
            dino.h = 40;
            dino.y = groundY - dino.h;
        }
    }
}

void Game::update(float dt){
    if(gameOver) return;

    // Dino physics
    const float gravity = 1700.0f; // px/s^2
    vy += gravity * dt;
    dino.y += vy * dt;

    // ground collision
    if(dino.y >= groundY - dino.h){
        dino.y = groundY - dino.h;
        vy = 0;
        onGround = true;
    }

    // update obstacles
    for(auto &ob : obstacles){
        ob.update(dt);
    }
    // remove off-screen obstacles
    obstacles.erase(std::remove_if(obstacles.begin(), obstacles.end(), [](const Obstacle &o){ return o.r.x + o.r.w < -50; }), obstacles.end());

    // spawn logic
    obstacleTimer += dt;
    if(obstacleTimer >= obstacleInterval){
        obstacleTimer = 0;
        spawnObstacle();
        // slightly randomize interval
        obstacleInterval = std::max(0.6f, obstacleInterval * randFloat(0.88f, 0.98f));
    }

    // speed up over time and increase score
    scoreTimer += dt;
    if(scoreTimer >= 0.1f){ // add 1 point per 0.1s
        score += 1;
        scoreTimer = 0;
    }
    // make game gradually faster
    gameSpeed += 2.5f * dt * 60.0f; // small increment proportional to time
    // adjust obstacle speeds
    for(auto &ob : obstacles){
        ob.speed = gameSpeed + (ob.speed - gameSpeed); // preserve variation
    }

    // collisions
    for(auto &ob : obstacles){
        // adjust dino hitbox when ducking a bit
        Rect dbox = dino;
        if(ducking){
            dbox.h = dino.h;
            dbox.y = dino.y;
            dbox.w = dino.w;
        }
        if(rectsIntersect(dbox, ob.r)){
            gameOver = true;
            break;
        }
    }
}

void Game::drawRect(const Rect &r){
    SDL_Rect rr = { (int)r.x, (int)r.y, (int)r.w, (int)r.h };
    SDL_RenderFillRect(ren, &rr);
}

void Game::drawText(const std::string &txt, int x, int y){
    if(!font) return;
    SDL_Color color = { 20, 20, 20, 255 };
    SDL_Surface* surf = TTF_RenderText_Blended(font, txt.c_str(), color);
    if(!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(ren, surf);
    SDL_FreeSurface(surf);
    if(!tex) return;
    int w,h; SDL_QueryTexture(tex, nullptr, nullptr, &w, &h);
    SDL_Rect dst = { x, y, w, h };
    SDL_RenderCopy(ren, tex, nullptr, &dst);
    SDL_DestroyTexture(tex);
}

void Game::render(){
    // background
    SDL_SetRenderDrawColor(ren, 245, 245, 245, 255);
    SDL_RenderClear(ren);

    // ground
    SDL_SetRenderDrawColor(ren, 86, 86, 86, 255);
    SDL_Rect g = {0, (int)groundY, WINDOW_W, WINDOW_H - (int)groundY};
    SDL_RenderFillRect(ren, &g);

    // dino (filled rect) - draw as dark rectangle with simple "leg" animation by toggling a small rect
    SDL_SetRenderDrawColor(ren, 20, 20, 20, 255);
    drawRect(dino);

    // simple eye
    SDL_Rect eye = { (int)(dino.x + dino.w*0.6f), (int)(dino.y + dino.h*0.2f), 4, 4 };
    SDL_RenderFillRect(ren, &eye);

    // obstacles
    SDL_SetRenderDrawColor(ren, 60, 60, 60, 255);
    for(auto &ob : obstacles) drawRect(ob.r);

    // score
    drawText("Score: " + std::to_string(score), WINDOW_W - 150, 12);

    // instructions or game over
    if(gameOver){
        drawText("GAME OVER - Press R or Space to restart", WINDOW_W/2 - 200, WINDOW_H/2 - 10);
        drawText("Final Score: " + std::to_string(score), WINDOW_W/2 - 80, WINDOW_H/2 + 20);
    } else {
        drawText("Space/Up: Jump  Down: Duck", 12, 12);
    }

    SDL_RenderPresent(ren);
}

void Game::run(){
    Uint64 last = SDL_GetPerformanceCounter();
    double freq = (double)SDL_GetPerformanceFrequency();
    SDL_Event e;

    while(running){
        while(SDL_PollEvent(&e)){
            handleEvent(e);
        }

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (now - last) / (float)freq;
        if(dt > 0.03f) dt = 0.03f; // cap delta to avoid huge jumps after pause
        last = now;

        update(dt);
        render();

        // Limit FPS a bit (vsync enabled in renderer if supported)
        SDL_Delay(1);
    }
}

int main(int argc, char** argv){
    Game game;
    if(!game.init()){
        std::cerr << "Failed to initialize game.\n";
        return 1;
    }
    game.run();
    return 0;
}
