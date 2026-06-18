#include "app.h"
#include "storage.h"
#include "translator.h"
#include "api_client.h"
#include "cJSON.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#endif

#ifdef _WIN32
int _putenv(const char *envstring);
#endif

static void trim_newline(char *text) {
    size_t length;

    if (text == NULL) {
        return;
    }

    length = strlen(text);
    if (length > 0U && text[length - 1U] == '\n') {
        text[length - 1U] = '\0';
    }
}

static int read_line(const char *prompt, char *buffer, unsigned int size) {
    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }

    if (fgets(buffer, (int)size, stdin) == NULL) {
        return 0;
    }

    trim_newline(buffer);
    return 1;
}

// Style selection removed: translations are plain text only.

void run_app(void) {
    char text[512];
    char language[64];
    char translated[1024];
    char command[16];
    (void)0; // styles removed
    int running = 1;

    if (!init_database()) {
        fprintf(stderr, "Erreur: Impossible d'initialiser la base de donnees\n");
        return;
    }

    if (!init_api_client()) {
        fprintf(stderr, "Erreur: Impossible d'initialiser l'API\n");
        close_database();
        return;
    }

#ifdef _WIN32
    /* Ensure console uses UTF-8 so non-latin scripts display better */
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    while (running) {
        puts("\n=== Assistant de traduction contextuel ===");
        puts("1. Traduire un texte");
        puts("2. Voir l'historique");
        puts("3. Rechercher par langue");
        puts("4. Supprimer l'historique");
        puts("5. Exporter en CSV");
        puts("6. Quitter");

        if (!read_line("Choix (1-6): ", command, sizeof command)) {
            puts("Lecture interrompue.");
            break;
        }

        switch (command[0]) {
            case '2':
                show_translation_history();
                break;

            case '3':
                if (!read_line("Langue a rechercher: ", language, sizeof language)) {
                    puts("Langue invalide.");
                } else {
                    search_translation_history(language);
                }
                break;

            case '4':
                clear_translation_history();
                break;

            case '5':
                export_translation_history_csv();
                break;

            case '6':
                running = 0;
                break;

            case '1':
                if (!read_line("Texte a traduire: ", text, sizeof text)) {
                    puts("Texte invalide.");
                    break;
                }

                if (strlen(text) == 0) {
                    puts("Le texte ne peut pas etre vide.");
                    break;
                }

                if (!read_line("Langue cible (ex: francais, anglais): ", language, sizeof language)) {
                    puts("Langue invalide.");
                    break;
                }

                if (strlen(language) == 0) {
                    puts("La langue ne peut pas etre vide.");
                    break;
                }

                if (!translate_text(text, language, translated, sizeof translated)) {
                    puts("Echec de la traduction.");
                    break;
                }
                printf("Texte source: %s\n", text);
                printf("Langue cible: %s\n", language);
                printf("Traduction: %s\n\n", translated);
                puts("Traduction sauvegardee en base de donnees.");
                break;

            default:
                puts("Choix invalide. Tapez 1, 2, 3, 4, 5 ou 6.");
                break;
        }
    }

    close_database();
    puts("\nAu revoir!");
}

int run_cli(int argc, char *argv[]) {
    // Support optional mode override: --mode <mode> (e.g. demo, huggingface) and --force-demo
    const char *mode_override = NULL;
    int force_demo = 0;
    int argi = 1;
    while (argi < argc) {
        if (strcmp(argv[argi], "--mode") == 0 && argi + 1 < argc) {
            mode_override = argv[argi + 1];
            // remove these two args by shifting
            for (int j = argi; j + 2 <= argc; j++) argv[j] = argv[j + 2];
            argc -= 2;
            continue;
        }
        if (strcmp(argv[argi], "--force-demo") == 0) {
            force_demo = 1;
            // remove this arg
            for (int j = argi; j + 1 <= argc; j++) argv[j] = argv[j + 1];
            argc -= 1;
            continue;
        }
        argi++;
    }

    if (mode_override) {
        {
#ifdef _WIN32
            char _envbuf[256];
            snprintf(_envbuf, sizeof _envbuf, "TRANSLATION_API_MODE=%s", mode_override);
            _putenv(_envbuf);
#else
            setenv("TRANSLATION_API_MODE", mode_override, 1);
#endif
        }
    }
    if (force_demo) {
#ifdef _WIN32
        _putenv("TRANSLATION_API_MODE=demo");
#else
        setenv("TRANSLATION_API_MODE", "demo", 1);
#endif
    }

    if (argc < 4 || strcmp(argv[1], "--translate") != 0) {
        fprintf(stderr, "Usage: %s [--mode MODE] --translate \"text\" \"language\"\n", argv[0]);
        return 1;
    }

    const char *text = argv[2];
    const char *language = argv[3];
    // styles removed

    if (!init_database()) {
        cJSON *root = cJSON_CreateObject();
        cJSON_AddStringToObject(root, "status", "error");
        cJSON_AddStringToObject(root, "message", "Database init failed");
        char *json_str = cJSON_PrintUnformatted(root);
        printf("%s\n", json_str);
        free(json_str);
        cJSON_Delete(root);
        return 1;
    }

    if (!init_api_client()) {
        cJSON *root = cJSON_CreateObject();
        cJSON_AddStringToObject(root, "status", "error");
        cJSON_AddStringToObject(root, "message", get_api_error());
        char *json_str = cJSON_PrintUnformatted(root);
        printf("%s\n", json_str);
        free(json_str);
        cJSON_Delete(root);
        close_database();
        return 1;
    }

    char translated[1024];
    if (!translate_text(text, language, translated, sizeof translated)) {
        cJSON *root = cJSON_CreateObject();
        cJSON_AddStringToObject(root, "status", "error");
        cJSON_AddStringToObject(root, "message", get_api_error());
        char *json_str = cJSON_PrintUnformatted(root);
        printf("%s\n", json_str);
        free(json_str);
        cJSON_Delete(root);
        close_database();
        return 1;
    }

    // Format output as clean JSON
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "status", "success");
    cJSON_AddStringToObject(root, "text", text);
    cJSON_AddStringToObject(root, "language", language);
    cJSON_AddStringToObject(root, "translation", translated);
    /* Include quality metric computed by translator (0.0 - 1.0) */
    cJSON_AddNumberToObject(root, "quality", get_last_translation_confidence());

    char *json_str = cJSON_PrintUnformatted(root);
    printf("%s\n", json_str);
    free(json_str);
    cJSON_Delete(root);

    close_database();
    return 0;
}
