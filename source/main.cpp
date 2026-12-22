#include <SDL.h>
#include <switch.h>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>

struct Target {
    float x, y, w, h, vx;
    int type; // 0 = citizen, 1 = car, 2 = bird
    bool hit;
    float slipTimer;
};

struct Splat {
    float x, y, w;
};

int main(int argc, char* argv[]) {
    srand(time(nullptr));
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK);
    SDL_Window* window = SDL_CreateWindow("MuddyHeightsNX", 0, 0, 1280, 720, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    // Initialize Switch controller
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    // Game State
    bool running = true;
    int score = 0;
    int foodUpgrade = 0; // 0: Normal, 1: Greasy (wider splat), 2: Spicy (faster steering)

    // Projectile State
    bool active = false;
    float px = 140.0f, py = 120.0f;
    float vx = 0.0f, vy = 0.0f;
    float power = 0.0f;
    bool charging = false;

    std::vector<Target> targets;
    std::vector<Splat> splats;
    int spawnTimer = 0;

    while (running && appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtonsHeld(&pad);
        u64 kUp = padGetButtonsUp(&pad);

        if (kDown & HidNpadButton_Plus) running = false;

        // Upgrade cycling with X/Y/B when not mid-air
        if (!active) {
            if ((kDown & HidNpadButton_X) && score >= 50) { score -= 50; foodUpgrade = 1; }
            if ((kDown & HidNpadButton_Y) && score >= 100) { score -= 100; foodUpgrade = 2; }
            if (kDown & HidNpadButton_B) { foodUpgrade = 0; }
        }

        // Launch & Mid-Air Control
        if (!active) {
            if (kHeld & HidNpadButton_A) {
                charging = true;
                power += 0.25f;
                if (power > 14.0f) power = 2.0f;
            }
            if ((kUp & HidNpadButton_A) && charging) {
                active = true;
                charging = false;
                px = 145.0f;
                py = 115.0f;
                vx = power;
                vy = -2.0f;
                power = 0.0f;
            }
        } else {
            float steerSpeed = (foodUpgrade == 2) ? 0.45f : 0.25f;
            if (kHeld & HidNpadButton_Left) vx -= steerSpeed;
            if (kHeld & HidNpadButton_Right) vx += steerSpeed;
            if (kHeld & HidNpadButton_Down) vy += 0.3f;

            vy += 0.22f; // Gravity
            px += vx;
            py += vy;

            // Ground impact
            if (py >= 660.0f) {
                float splatWidth = (foodUpgrade == 1) ? 70.0f : 35.0f;
                splats.push_back({px - splatWidth / 2.0f, 665.0f, splatWidth});
                active = false;
            }
            // Off-screen reset
            if (px > 1280.0f || px < 0.0f) active = false;
        }

        // Spawn targets
        if (++spawnTimer > 75) {
            spawnTimer = 0;
            int r = rand() % 10;
            if (r < 6) targets.push_back({1280.0f, 615.0f, 24.0f, 50.0f, -2.2f, 0, false, 0}); // Citizen
            else if (r < 9) targets.push_back({1280.0f, 625.0f, 75.0f, 40.0f, -5.5f, 1, false, 0}); // Car
            else targets.push_back({1280.0f, 220.0f + (rand() % 180), 30.0f, 16.0f, -3.5f, 2, false, 0}); // Bird
        }

        // Update targets & collisions
        for (size_t i = 0; i < targets.size(); ) {
            Target& t = targets[i];
            if (t.slipTimer > 0) {
                t.slipTimer -= 1.0f;
            } else {
                t.x += t.vx;
            }

            // Direct hit check
            if (active && !t.hit && px + 14 > t.x && px < t.x + t.w && py + 14 > t.y && py < t.y + t.h) {
                t.hit = true;
                score += (t.type == 2) ? 50 : (t.type == 1 ? 25 : 15);
                active = false;
            }

            // Ground splat slip check for citizens
            if (t.type == 0 && !t.hit) {
                for (const auto& s : splats) {
                    if (t.x + t.w > s.x && t.x < s.x + s.w) {
                        t.hit = true;
                        t.slipTimer = 60.0f;
                        score += 10;
                        break;
                    }
                }
            }

            if (t.x < -100.0f) targets.erase(targets.begin() + i);
            else ++i;
        }

        // Render Scene
        SDL_SetRenderDrawColor(renderer, 115, 185, 235, 255); // Sky
        SDL_RenderClear(renderer);

        // Building & Balcony
        SDL_SetRenderDrawColor(renderer, 90, 95, 105, 255);
        SDL_Rect building = {0, 130, 140, 540};
        SDL_RenderFillRect(renderer, &building);
        SDL_SetRenderDrawColor(renderer, 60, 60, 65, 255);
        SDL_Rect balcony = {130, 120, 30, 15};
        SDL_RenderFillRect(renderer, &balcony);

        // Player Character on Roof
        SDL_SetRenderDrawColor(renderer, 240, 200, 170, 255);
        SDL_Rect player = {125, 85, 22, 35};
        SDL_RenderFillRect(renderer, &player);

        // Street & Sewer Drain
        SDL_SetRenderDrawColor(renderer, 55, 55, 60, 255);
        SDL_Rect street = {0, 670, 1280, 50};
        SDL_RenderFillRect(renderer, &street);

        // Power Meter
        if (charging) {
            SDL_SetRenderDrawColor(renderer, 255, 220, 40, 255);
            SDL_Rect meter = {110, 60, (int)(power * 6), 12};
            SDL_RenderFillRect(renderer, &meter);
        }

        // Splats
        SDL_SetRenderDrawColor(renderer, 110, 65, 25, 255);
        for (const auto& s : splats) {
            SDL_Rect sr = {(int)s.x, (int)s.y, (int)s.w, 6};
            SDL_RenderFillRect(renderer, &sr);
        }

        // Targets
        for (const auto& t : targets) {
            if (t.hit) SDL_SetRenderDrawColor(renderer, 130, 80, 30, 255); // Soiled
            else if (t.type == 0) SDL_SetRenderDrawColor(renderer, 45, 170, 85, 255); // Citizen
            else if (t.type == 1) SDL_SetRenderDrawColor(renderer, 210, 50, 50, 255); // Car
            else SDL_SetRenderDrawColor(renderer, 245, 245, 245, 255); // Bird

            SDL_Rect tr = {(int)t.x, (int)t.y, (int)t.w, (int)t.h};
            SDL_RenderFillRect(renderer, &tr);
        }

        // Active Projectile
        if (active) {
            SDL_SetRenderDrawColor(renderer, 110, 65, 25, 255);
            SDL_Rect proj = {(int)px, (int)py, 14, 14};
            SDL_RenderFillRect(renderer, &proj);
        }

        // Score & Upgrade Indicator Bars (Top-Right)
        SDL_SetRenderDrawColor(renderer, 40, 200, 90, 255);
        SDL_Rect scoreBar = {950, 30, std::min(score, 300), 18};
        SDL_RenderFillRect(renderer, &scoreBar);

        if (foodUpgrade > 0) {
            SDL_SetRenderDrawColor(renderer, foodUpgrade == 1 ? 255 : 220, foodUpgrade == 1 ? 180 : 40, 40, 255);
            SDL_Rect upgBadge = {950, 55, 60, 12};
            SDL_RenderFillRect(renderer, &upgBadge);
        }

        SDL_RenderPresent(renderer);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
