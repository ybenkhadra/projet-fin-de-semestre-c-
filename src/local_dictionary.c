#include "translation_common.h"
#include "cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static void str_lower(const char *in, char *out, size_t out_size) {
    size_t i;
    for (i = 0; i + 1 < out_size && in[i]; i++) out[i] = (char)tolower((unsigned char)in[i]);
    out[i] = '\0';
}

static int lookup_in_file(const char *path, const char *key_lower, const char *target_language, char *out, unsigned int out_size) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[1024];
    while (fgets(line, sizeof line, f) != NULL) {
        cJSON *root = cJSON_Parse(line);
        if (!root) continue;
        cJSON *src = cJSON_GetObjectItem(root, "source");
        cJSON *tgt = cJSON_GetObjectItem(root, "target");
        cJSON *lang = cJSON_GetObjectItem(root, "lang");
        if (src && cJSON_IsString(src) && tgt && cJSON_IsString(tgt)) {
            char src_low[512];
            str_lower(src->valuestring, src_low, sizeof src_low);
            if (strcmp(src_low, key_lower) == 0) {
                // If a target_language is provided, check lang field if present
                if (target_language && lang && cJSON_IsString(lang)) {
                    // compare language strings case-insensitively
                    char lang_low[128];
                    str_lower(lang->valuestring, lang_low, sizeof lang_low);
                    char tgt_lang_low[128];
                    str_lower(target_language, tgt_lang_low, sizeof tgt_lang_low);
                    if (strcmp(lang_low, tgt_lang_low) != 0) {
                        cJSON_Delete(root);
                        continue;
                    }
                }
                strncpy(out, tgt->valuestring, out_size - 1);
                out[out_size - 1] = '\0';
                cJSON_Delete(root);
                fclose(f);
                return 1;
            }
        }
        cJSON_Delete(root);
    }
    fclose(f);
    return 0;
}

int local_dictionary_lookup(const char *source, const char *target_language, char *out, unsigned int out_size) {
    if (!source || !out || out_size == 0) return 0;
    char key[512];
    str_lower(source, key, sizeof key);

    // check local dictionary first
    if (lookup_in_file("data/local_dictionary.jsonl", key, target_language, out, out_size)) return 1;

    // then check the general vocabulary
    if (lookup_in_file("data/vocabulary.jsonl", key, target_language, out, out_size)) return 1;

    return 0;
}
