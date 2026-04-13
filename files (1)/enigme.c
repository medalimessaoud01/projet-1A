// ======== Enigme Menu + Quiz complet (version compatible repo) =========
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "enigme.h"   // <-- header du module

// Structure déjà présente dans le code (menu_t)
extern struct menu_t enigma_menu_data;
extern int running;                    // variable globale de main.c
extern int quiz_active;

// Variables globales pour le quiz (à ajouter en haut de enigme.c)
Enigme *current_enigme = NULL;
int enigma_result = 0;   // 1 = succès (revive character), -1 = échec, 0 = en cours
int quiz_correct_count = 0;   // nombre de bonnes réponses dans la session actuelle
int quiz_answered_count = 0;  // nombre total de questions déjà répondues
int quiz_score = 0;      // score final du quiz (nombre de bonnes reponses)

// Sons de feedback (courts) pour reponse correcte / incorrecte
static Mix_Chunk *quiz_sfx_correct = NULL;
static Mix_Chunk *quiz_sfx_wrong = NULL;
static int quiz_sfx_loaded = 0;

// ====================== GÉNÉRATION ALÉATOIRE (Atelier-Enigme.pdf) ======================
Enigme* generer_enigme(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) { printf("Erreur enigmes.txt\n"); return NULL; }

    // Format attendu du fichier:
    // ligne 1: nombre total de questions
    // puis pour chaque question: question + 3 reponses + index reponse correcte (1..3)
    int nb;
    fscanf(f, "%d\n", &nb);
    int chosen = rand() % nb;  // choisir une question aleatoire

    Enigme *e = malloc(sizeof(Enigme));
    memset(e, 0, sizeof(Enigme));

    // Sauter jusqu'à la question choisie
    char line[256];
    for (int i = 0; i < chosen; i++)
        for (int j = 0; j < 5; j++) fgets(line, sizeof(line), f);

    // Lecture de la question choisie puis suppression du retour ligne '\n'
    fgets(e->question, 256, f); e->question[strcspn(e->question,"\n")] = 0;
    for (int i = 0; i < 3; i++) {
        // Lecture des 3 propositions de reponse
        fgets(e->rep[i], 256, f); e->rep[i][strcspn(e->rep[i],"\n")] = 0;
    }

    // Le fichier stocke 1..3, le code utilise 0..2
    int correct; fscanf(f, "%d", &correct);
    e->bonne_reponse = correct - 1;

    fclose(f);
    return e;
}

// ====================== CRÉATION TEXTURES (à appeler quand quiz_active passe à 1) ======================
void create_quiz_textures(SDL_Renderer *renderer, TTF_Font *font) {
    // Protection: rien a creer si aucune enigme courante
    if (!current_enigme) return;

    SDL_Color white = {255,255,255,255};
    SDL_Color black = {0,0,0,255};

    // Convertir le texte question en surface puis en texture GPU
    SDL_Surface *qsurf = TTF_RenderText_Blended(font, current_enigme->question, white);
    current_enigme->tex_question = SDL_CreateTextureFromSurface(renderer, qsurf);
    SDL_FreeSurface(qsurf);

    // Meme principe pour les 3 reponses
    for (int i = 0; i < 3; i++) {
        SDL_Surface *asurf = TTF_RenderText_Blended(font, current_enigme->rep[i], black);
        current_enigme->tex_rep[i] = SDL_CreateTextureFromSurface(renderer, asurf);
        SDL_FreeSurface(asurf);
    }
}

void free_current_enigme(void) {
    // Fonction de nettoyage pour eviter les fuites memoire (malloc + textures)
    if (!current_enigme) return;

    // Liberer les textures SDL associees a la question courante
    if (current_enigme->tex_question) {
        SDL_DestroyTexture(current_enigme->tex_question);
    }

    for (int i = 0; i < 3; i++) {
        if (current_enigme->tex_rep[i]) {
            SDL_DestroyTexture(current_enigme->tex_rep[i]);
        }
    }

    free(current_enigme);
    current_enigme = NULL;
}

int get_quiz_score(void) {
    // Getter simple pour reutiliser le score depuis d'autres fonctions/fichiers
    return quiz_score;
}

void copy_quiz_score_to(int *score_var) {
    // Alternative si vous voulez remplir une variable via pointeur
    if (score_var) {
        *score_var = quiz_score;
    }
}

void load_quiz_answer_sfx(void) {
    // Chargement "lazy": on charge les sons seulement a la 1ere utilisation.
    // Cela evite le cout d'acces disque sur chaque reponse.
    if (quiz_sfx_loaded) return;
    quiz_sfx_loaded = 1;

    // Essai de chemins courants (adaptez selon votre projet).
    // Si le premier chemin echoue, on tente un fallback.
    quiz_sfx_correct = Mix_LoadWAV("assets/sfx/correct.wav");
    if (!quiz_sfx_correct) quiz_sfx_correct = Mix_LoadWAV("assets/correct.wav");

    quiz_sfx_wrong = Mix_LoadWAV("assets/sfx/wrong.wav");
    if (!quiz_sfx_wrong) quiz_sfx_wrong = Mix_LoadWAV("assets/wrong.wav");
}

void play_quiz_answer_sfx(int is_correct) {
    // Garantit que les sons sont disponibles avant de jouer le feedback.
    load_quiz_answer_sfx();

    // Selectionne le son selon le resultat de la reponse.
    Mix_Chunk *sfx = is_correct ? quiz_sfx_correct : quiz_sfx_wrong;

    // Lecture non bloquante sur un canal libre.
    // Si le fichier n'a pas ete charge, on ignore sans faire planter le jeu.
    if (sfx) {
        Mix_PlayChannel(-1, sfx, 0);
    }
}

// ====================== MISE À JOUR handle_enigma_events ======================
void handle_enigma_events(SDL_Event *event, SDL_Renderer *renderer, TTF_Font *font) {
    // Bloc 1: clic sur une reponse quand le quiz est actif
    if (event->type == SDL_MOUSEBUTTONDOWN && quiz_active && current_enigme) {
        int x = event->button.x;
        int y = event->button.y;

        // Les 3 boutons de réponses (positions déjà définies dans leur code)
        SDL_Rect ans_buttons[3] = {{100,150,150,40},{225,150,150,40},{350,150,150,40}};

        for (int i = 0; i < 3; i++) {
            // Verifier si le clic tombe dans le rectangle de la reponse i
            if (x > ans_buttons[i].x && x < ans_buttons[i].x + ans_buttons[i].w &&
                y > ans_buttons[i].y && y < ans_buttons[i].y + ans_buttons[i].h) {

                // Mise a jour du compteur de bonnes reponses
                if (i == current_enigme->bonne_reponse) {
                    quiz_correct_count++;
                    printf("Bonne reponse !\n");
                    play_quiz_answer_sfx(1);
                } else {
                    printf("Mauvaise reponse.\n");
                    play_quiz_answer_sfx(0);
                }

                // Une reponse vient d'etre donnee (correcte ou non)
                quiz_answered_count++;
                free_current_enigme();

                // Tant que 3 questions n'ont pas ete traitees, charger la suivante
                if (quiz_answered_count < QUIZ_TOTAL_QUESTIONS) {
                    // Le quiz continue: on prepare une nouvelle question
                    current_enigme = generer_enigme("assets/enigmes.txt");
                    if (current_enigme) {
                        create_quiz_textures(renderer, font);
                    } else {
                        // Erreur de chargement: forcer echec et sortir du quiz
                        enigma_result = -1;
                        quiz_active = 0;
                        Mix_HaltChannel(-1);
                    }
                } else {
                    // Fin du quiz: on fige le score final puis on decide succes/echec
                    quiz_score = quiz_correct_count;
                    if (quiz_correct_count >= 2) {
                        // Regle de reussite: au moins 2 bonnes reponses sur 3
                        enigma_result = 1;
                        printf("Quiz termine: %d/%d bonnes reponses. Succes.\n", quiz_correct_count, QUIZ_TOTAL_QUESTIONS);
                    } else {
                        enigma_result = -1;
                        printf("Quiz termine: %d/%d bonnes reponses. Echec.\n", quiz_correct_count, QUIZ_TOTAL_QUESTIONS);
                    }

                    // Fin de session quiz
                    quiz_active = 0;
                    Mix_HaltChannel(-1);   // arrête la musique suspense
                }
                return;
            }
        }
    }

    // Bloc 2: clic sur le bouton QUIZ depuis le menu (lancement d'une nouvelle session)
    if (event->type == SDL_MOUSEBUTTONDOWN) {
        int x = event->button.x, y = event->button.y;
        SDL_Point p = {x, y};

        if (SDL_PointInRect(&p, &enigma_menu_data.buttons[0].position)) {  // Quiz
            // Nouvelle session: reset complet de l'etat
            quiz_correct_count = 0;
            quiz_answered_count = 0;
            quiz_score = 0;
            enigma_result = 0;
            free_current_enigme();
            quiz_active = 1;

            // Charger la 1ere question de la session
            current_enigme = generer_enigme("assets/enigmes.txt");
            if (current_enigme) create_quiz_textures(renderer, font);

            // Lancer le son du quiz
            Mix_PlayChannel(-1, quiz_music, 0);
        }
    }
}

// ====================== RENDU (mise à jour de enigma_menu) ======================
void enigma_menu(SDL_Renderer *renderer, TTF_Font *font, int mouse_x, int mouse_y) {
    // ... (leur code existant pour le fond et les boutons Quiz/Puzzle) ...

    // Afficher l'overlay quiz seulement quand une question est active
    if (quiz_active && current_enigme) {
        // Bande question
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
        SDL_RenderFillRect(renderer, &quiz_band);
        SDL_RenderCopy(renderer, current_enigme->tex_question, NULL, &quiz_band);

        // 3 boutons réponses
        SDL_Rect ans_buttons[3] = {{100,150,150,40},{225,150,150,40},{350,150,150,40}};
        for (int i = 0; i < 3; i++) {
            SDL_RenderCopy(renderer, current_enigme->tex_rep[i], NULL, &ans_buttons[i]);
        }
    }
}
