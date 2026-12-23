#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <thread>
#include "engine/core/jobs.h"

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("til I die!", 1280, 720, SDL_WINDOW_VULKAN);
    if (!window) {
        SDL_Log("%s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    unsigned count = std::max(2u, std::thread::hardware_concurrency()) - 1;
    JobSystem jobs(count);
    jobs.submit([count] { SDL_Log("Job system running with %u workers", count); });
    jobs.wait();

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event))
            if (event.type == SDL_EVENT_QUIT)
                running = false;
        SDL_Delay(1);
    }

    SDL_DestroyWindow(window);
    SDL_Quit();
}
