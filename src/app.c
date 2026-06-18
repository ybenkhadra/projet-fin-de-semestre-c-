#include "app.h"
#include "storage.h"
#include "translator.h"
#include "api_client.h"
#include "cJSON.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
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

/* Read supported languages from JSONL files and let the user pick one.
 * Returns 1 on success and fills `out` with the chosen language.
 */
static int pick_language(char *out, size_t out_size) {
    const char *files[] = { "data/local_dictionary.jsonl", "data/vocabulary.jsonl" };
    const int max_files = sizeof files / sizeof files[0];
    const int max_langs = 128;
    char *langs[max_langs];
    int langs_len = 0;

    for (int f = 0; f < max_files; f++) {
        FILE *fp = fopen(files[f], "r");
        if (!fp) continue;
        char line[1024];
        while (fgets(line, sizeof line, fp) != NULL) {
            cJSON *root = cJSON_Parse(line);
            if (!root) continue;
            cJSON *lang = cJSON_GetObjectItem(root, "lang");
            if (lang && cJSON_IsString(lang)) {
                // lower-case normalize
                char low[128];
                size_t i;
                for (i = 0; i + 1 < sizeof low && lang->valuestring[i]; i++) low[i] = (char)tolower((unsigned char)lang->valuestring[i]);
                low[i] = '\0';
                // check uniqueness
                int found = 0;
                for (int k = 0; k < langs_len; k++) {
                    if (strcmp(langs[k], low) == 0) { found = 1; break; }
                }
                if (!found && langs_len < max_langs) {
                    langs[langs_len] = malloc(strlen(low) + 1);
                    if (langs[langs_len]) strcpy(langs[langs_len], low);
                    langs_len++;
                }
            }
            cJSON_Delete(root);
        }
        fclose(fp);
    }

    if (langs_len == 0) return 0;

    // sort languages
    qsort(langs, langs_len, sizeof(char*), (int (*)(const void*, const void*)) strcmp);

    printf("\nLangues disponibles:\n");
    for (int i = 0; i < langs_len; i++) {
        printf("%2d. %s\n", i+1, langs[i]);
    }

    char choice[128];
    if (!read_line("Choix (numero ou nom): ", choice, sizeof choice)) {
        for (int i = 0; i < langs_len; i++) free(langs[i]);
        return 0;
    }

    // try parse number
    int idx = 0;
    if (sscanf(choice, "%d", &idx) == 1 && idx >= 1 && idx <= langs_len) {
        strncpy(out, langs[idx-1], out_size-1);
        out[out_size-1] = '\0';
        for (int i = 0; i < langs_len; i++) free(langs[i]);
        return 1;
    }

    // otherwise match by name (case-insensitive)
    for (int i = 0; i < langs_len; i++) {
        if (strcmp(langs[i], choice) == 0) {
            strncpy(out, langs[i], out_size-1);
            out[out_size-1] = '\0';
            for (int j = 0; j < langs_len; j++) free(langs[j]);
            return 1;
        }
    }

    // no match
    fprintf(stderr, "Langue invalide.\n");
    for (int i = 0; i < langs_len; i++) free(langs[i]);
    return 0;
}

/* Print the supported languages list (read-only) without prompting. */
static void print_supported_languages(void) {
    const char *files[] = { "data/local_dictionary.jsonl", "data/vocabulary.jsonl" };
    const int max_files = sizeof files / sizeof files[0];
    const int max_langs = 128;
    char *langs[max_langs];
    int langs_len = 0;

    for (int f = 0; f < max_files; f++) {
        FILE *fp = fopen(files[f], "r");
        if (!fp) continue;
        char line[1024];
        while (fgets(line, sizeof line, fp) != NULL) {
            cJSON *root = cJSON_Parse(line);
            if (!root) continue;
            cJSON *lang = cJSON_GetObjectItem(root, "lang");
            if (lang && cJSON_IsString(lang)) {
                char low[128];
                size_t i;
                for (i = 0; i + 1 < sizeof low && lang->valuestring[i]; i++) low[i] = (char)tolower((unsigned char)lang->valuestring[i]);
                low[i] = '\0';
                int found = 0;
                for (int k = 0; k < langs_len; k++) {
                    if (strcmp(langs[k], low) == 0) { found = 1; break; }
                }
                if (!found && langs_len < max_langs) {
                    langs[langs_len] = malloc(strlen(low) + 1);
                    if (langs[langs_len]) strcpy(langs[langs_len], low);
                    langs_len++;
                }
            }
            cJSON_Delete(root);
        }
        fclose(fp);
    }

    if (langs_len == 0) return;

    qsort(langs, langs_len, sizeof(char*), (int (*)(const void*, const void*)) strcmp);

    printf("\nLangues supportees:\n");
    for (int i = 0; i < langs_len; i++) {
        printf("%2d. %s\n", i+1, langs[i]);
        free(langs[i]);
    }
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

                /* Show full supported languages list first (user requested) */
                print_supported_languages();
                if (!pick_language(language, sizeof language)) {
                    puts("Langue invalide ou aucune langue disponible.");
                    break;
                }

                if (!translate_text(text, language, translated, sizeof translated)) {
                    puts("Echec de la traduction.");
                    break;
                }
                printf("\n=== Traduction (immédiate) ===\n");
                printf("Source : %s\n", text);
                printf("Cible  : %s\n", language);
                printf("Result : %s\n", translated);
                printf("=============================\n\n");
                /* Still save to DB but translation is shown immediately above */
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
        if (strcmp(argv[argi], "--provider") == 0 && argi + 1 < argc) {
            mode_override = argv[argi + 1];
            for (int j = argi; j + 2 <= argc; j++) argv[j] = argv[j + 2];
            argc -= 2;
            continue;
        }
        if (strcmp(argv[argi], "--dict-only") == 0) {
#ifdef _WIN32
            _putenv("DICT_ONLY=1");
#else
            setenv("DICT_ONLY", "1", 1);
#endif
            for (int j = argi; j + 1 <= argc; j++) argv[j] = argv[j + 1];
            argc -= 1;
            continue;
        }
        if (strcmp(argv[argi], "--force-demo") == 0) {
            force_demo = 1;
            // remove this arg
            for (int j = argi; j + 1 <= argc; j++) argv[j] = argv[j + 1];
            argc -= 1;
            continue;
        }
        if (strcmp(argv[argi], "--auto-learn") == 0) {
            // enable AUTO_LEARN via env
#ifdef _WIN32
            _putenv("AUTO_LEARN=1");
#else
            setenv("AUTO_LEARN", "1", 1);
#endif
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

#ifdef _WIN32
    /* Ensure console uses UTF-8 for single-shot CLI output as well */
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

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
    /* Indicate whether the backend learned any vocabulary (readable by callers). */
    const char *auto_learn = getenv("AUTO_LEARN");
    cJSON_AddBoolToObject(root, "auto_learn_enabled", auto_learn && strcmp(auto_learn, "1") == 0);

    char *json_str = cJSON_PrintUnformatted(root);
    printf("%s\n", json_str);
    free(json_str);
    cJSON_Delete(root);

    close_database();
    return 0;
}
