// ======== main.c =========
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "enigme.h"   // <-- donne accès à Enigme, handle_enigma_events, enigma_menu, etc.

// ====================== VARIABLES GLOBALES DE main.c ======================
int running = 1;
int quiz_active = 0;

// ====================== POINT D'ENTRÉE ======================
int main(int argc, char *argv[]) {
    srand((unsigned int)time(NULL));

    // --- Initialisation SDL ---
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    TTF_Init();
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);

    SDL_Window   *window   = SDL_CreateWindow("Jeu", SDL_WINDOWPOS_CENTERED,
                                               SDL_WINDOWPOS_CENTERED, 800, 600, 0);
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    TTF_Font     *font     = TTF_OpenFont("assets/font.ttf", 20);

    // --- Boucle principale ---
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = 0;

            // Déléguer les événements du quiz au module enigme
            handle_enigma_events(&event, renderer, font);
        }

        // --- Rendu ---
        SDL_SetRenderDrawColor(renderer, 30, 30, 30, 255);
        SDL_RenderClear(renderer);

        // Afficher le menu énigme (overlay quiz inclus)
        int mx, my;
        SDL_GetMouseState(&mx, &my);
        enigma_menu(renderer, font, mx, my);

        SDL_RenderPresent(renderer);

        // --- Vérification du résultat du quiz après chaque frame ---
        if (enigma_result == 1) {
            printf("Personnage revive !\n");
            // → appeler ici le code de résurrection du personnage
            enigma_result = 0;   // reset pour la prochaine mort
        } else if (enigma_result == -1) {
            printf("Quiz echoue, game over.\n");
            enigma_result = 0;
            // → appeler ici le code de game over
        }
    }

    // --- Nettoyage ---
    free_current_enigme();
    TTF_CloseFont(font);
    Mix_CloseAudio();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
