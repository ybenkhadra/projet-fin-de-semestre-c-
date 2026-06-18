#ifdef _WIN32
#include <stdio.h>
FILE *_popen(const char *command, const char *mode);
int _pclose(FILE *stream);
#define popen _popen
#define pclose _pclose
#else
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#endif

#include "api_client.h"
#include "cJSON.h"

#ifdef USE_LIBCURL
#include <curl/curl.h>
#endif

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <stdio.h>

static char g_api_error[512] = "";

static char *local_strdup(const char *s) {
    if (s == NULL) return NULL;
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

// Simple Levenshtein distance for short-string fuzzy matching
static int levenshtein_distance(const char *s1, const char *s2) {
    size_t len1 = strlen(s1), len2 = strlen(s2);
    if (len1 == 0) return (int)len2;
    if (len2 == 0) return (int)len1;
    // Limit matrix to reasonable size to avoid large allocations
    if (len1 > 512 || len2 > 512) return 1000;
    int *prev = malloc((len2 + 1) * sizeof(int));
    int *cur = malloc((len2 + 1) * sizeof(int));
    if (!prev || !cur) { free(prev); free(cur); return 1000; }
    for (size_t j = 0; j <= len2; j++) prev[j] = (int)j;
    for (size_t i = 1; i <= len1; i++) {
        cur[0] = (int)i;
        for (size_t j = 1; j <= len2; j++) {
            int cost = (s1[i-1] == s2[j-1]) ? 0 : 1;
            int a = prev[j] + 1;
            int b = cur[j-1] + 1;
            int c = prev[j-1] + cost;
            int v = a < b ? a : b;
            if (c < v) v = c;
            cur[j] = v;
        }
        int *tmp = prev; prev = cur; cur = tmp;
    }
    int res = prev[len2];
    free(prev); free(cur);
    return res;
}

static const char *map_lang_code(const char *lang) {
    if (!lang) return NULL;
    char low[64]; size_t i;
    for (i = 0; i + 1 < sizeof low && lang[i]; i++) low[i] = (char)tolower((unsigned char)lang[i]);
    low[i] = '\0';
    if (strcmp(low, "fr") == 0 || strcmp(low, "francais") == 0 || strcmp(low, "french") == 0) return "fr";
    if (strcmp(low, "es") == 0 || strcmp(low, "espanol") == 0 || strcmp(low, "spanish") == 0) return "es";
    if (strcmp(low, "pt") == 0 || strcmp(low, "portuguese") == 0 || strcmp(low, "portuguais") == 0) return "pt";
    if (strcmp(low, "sv") == 0 || strcmp(low, "swedish") == 0 || strcmp(low, "svenska") == 0) return "sv";
    if (strcmp(low, "it") == 0 || strcmp(low, "italiano") == 0 || strcmp(low, "italian") == 0) return "it";
    if (strcmp(low, "de") == 0 || strcmp(low, "deutsch") == 0 || strcmp(low, "german") == 0) return "de";
    if (strcmp(low, "ar") == 0 || strcmp(low, "arabe") == 0 || strcmp(low, "arabic") == 0) return "ar";
    if (strcmp(low, "en") == 0 || strcmp(low, "anglais") == 0 || strcmp(low, "english") == 0) return "en";
    if (strcmp(low, "tr") == 0 || strcmp(low, "turkish") == 0) return "tr";
    return NULL;
}

// Styles removed: demo outputs use a neutral marker.

int init_api_client(void) {
    const char *api_key = getenv("OPENAI_API_KEY");
    const char *gemini_key = getenv("GEMINI_API_KEY");
    const char *api_mode = getenv("TRANSLATION_API_MODE");

    const char *model_env = getenv("TRANSLATION_API_MODEL");

    if (api_mode == NULL) {
        api_mode = "demo";
    }

    if (strcmp(api_mode, "demo") == 0) {
        printf("[API] Mode demo active\n");
        return 1;
    }

    if (strcmp(api_mode, "openai") == 0 && api_key == NULL) {
        snprintf(g_api_error, sizeof g_api_error, "OPENAI_API_KEY non configuree");
        return 0;
    }

    if (strcmp(api_mode, "gemini") == 0 && gemini_key == NULL) {
        snprintf(g_api_error, sizeof g_api_error, "GEMINI_API_KEY non configuree");
        return 0;
    }
    if (strcmp(api_mode, "huggingface") == 0) {
        const char *hf_key = getenv("HUGGINGFACE_API_KEY");
        if (hf_key == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "HUGGINGFACE_API_KEY non configuree");
            return 0;
        }
    }
    if (model_env && strcmp(api_mode, "openai") == 0) {
        printf("[API] Mode %s configure (model=%s)\n", api_mode, model_env);
    } else {
        printf("[API] Mode %s configure\n", api_mode);
    }
    return 1;
}

const char *get_api_error(void) {
    return g_api_error[0] != '\0' ? g_api_error : "Aucune erreur";
}

static int format_translation_demo(const char *text, const char *target_language, char *output, unsigned int output_size) {
    // Simple demo translator: try to replace words using data/vocabulary.jsonl
    const char *vocab_path = "data/vocabulary.jsonl";
    const char *local_path = "data/local_dictionary.jsonl";

    // Read local dictionary first (if present), then fallback to vocabulary
    typedef struct { char *src; char *tgt; } pair_t;
    pair_t *pairs = NULL;
    size_t pairs_len = 0;
    char line[1024];

    FILE *fl = fopen(local_path, "r");
    if (fl != NULL) {
        while (fgets(line, sizeof line, fl) != NULL) {
            cJSON *root = cJSON_Parse(line);
            if (!root) { continue; }
            cJSON *src = cJSON_GetObjectItem(root, "source");
            cJSON *tgt = cJSON_GetObjectItem(root, "target");
            if (src && cJSON_IsString(src) && tgt && cJSON_IsString(tgt)) {
                cJSON *lang = cJSON_GetObjectItem(root, "lang");
                int lang_ok = 1;
                if (lang && cJSON_IsString(lang) && target_language) {
                    // normalize language names to codes when possible
                    char lang_low[128];
                    size_t i;
                    for (i = 0; i + 1 < sizeof lang_low && lang->valuestring[i]; i++) lang_low[i] = (char)tolower((unsigned char)lang->valuestring[i]);
                    lang_low[i] = '\0';
                    const char *pair_code = map_lang_code(lang_low);
                    // normalize target_language provided by user
                    char tgt_low[128];
                    for (i = 0; i + 1 < sizeof tgt_low && target_language[i]; i++) tgt_low[i] = (char)tolower((unsigned char)target_language[i]);
                    tgt_low[i] = '\0';
                    const char *tgt_code = map_lang_code(tgt_low);
                    if (pair_code && tgt_code) {
                        if (strcmp(pair_code, tgt_code) != 0) lang_ok = 0;
                    } else {
                        if (strcmp(lang_low, tgt_low) != 0) lang_ok = 0;
                    }
                }
                if (lang_ok) {
                    pair_t p;
                    p.src = local_strdup(src->valuestring);
                    p.tgt = local_strdup(tgt->valuestring);
                    pair_t *tmp = realloc(pairs, (pairs_len + 1) * sizeof(pair_t));
                    if (tmp) {
                        pairs = tmp;
                        pairs[pairs_len++] = p;
                    } else {
                        free(p.src); free(p.tgt);
                    }
                }
            }
            cJSON_Delete(root);
        }
        fclose(fl);
    }

    FILE *fv = fopen(vocab_path, "r");
    if (fv != NULL) {
        while (fgets(line, sizeof line, fv) != NULL) {
            cJSON *root = cJSON_Parse(line);
            if (!root) continue;
            cJSON *src = cJSON_GetObjectItem(root, "source");
            cJSON *tgt = cJSON_GetObjectItem(root, "target");
            if (src && cJSON_IsString(src) && tgt && cJSON_IsString(tgt)) {
                cJSON *lang = cJSON_GetObjectItem(root, "lang");
                int lang_ok = 1;
                if (lang && cJSON_IsString(lang) && target_language) {
                    // normalize language names to codes when possible (use map_lang_code)
                    char lang_low[128]; size_t i;
                    for (i = 0; i + 1 < sizeof lang_low && lang->valuestring[i]; i++) lang_low[i] = (char)tolower((unsigned char)lang->valuestring[i]);
                    lang_low[i] = '\0';
                    const char *pair_code = map_lang_code(lang_low);
                    char tgt_low[128];
                    for (i = 0; i + 1 < sizeof tgt_low && target_language[i]; i++) tgt_low[i] = (char)tolower((unsigned char)target_language[i]);
                    tgt_low[i] = '\0';
                    const char *tgt_code = map_lang_code(tgt_low);
                    if (pair_code && tgt_code) {
                        if (strcmp(pair_code, tgt_code) != 0) lang_ok = 0;
                    } else {
                        if (strcmp(lang_low, tgt_low) != 0) lang_ok = 0;
                    }
                }
                if (lang_ok) {
                    pair_t p;
                    p.src = local_strdup(src->valuestring);
                    p.tgt = local_strdup(tgt->valuestring);
                    pair_t *tmp = realloc(pairs, (pairs_len + 1) * sizeof(pair_t));
                    if (tmp) {
                        pairs = tmp;
                        pairs[pairs_len++] = p;
                    } else {
                        free(p.src); free(p.tgt);
                    }
                }
            }
            cJSON_Delete(root);
        }
        fclose(fv);
    }

    // If neither file existed or produced entries, fallback to stub
    if (pairs_len == 0) {
        if (snprintf(output, output_size,
                     "[demo %s] Traduction contextuelle: %s",
                     target_language,
                     text) < 0) {
            return 0;
        }
        return 1;
    }

    // Exact whole-text match (prefer phrase-level exact translations)
    char text_low[4096];
    size_t tii = 0;
    for (tii = 0; tii + 1 < sizeof text_low && text[tii]; tii++) text_low[tii] = (char)tolower((unsigned char)text[tii]);
    text_low[tii] = '\0';
    for (size_t p = 0; p < pairs_len; p++) {
        char src_low[4096]; size_t si = 0;
        for (si = 0; si + 1 < sizeof src_low && pairs[p].src[si]; si++) src_low[si] = (char)tolower((unsigned char)pairs[p].src[si]);
        src_low[si] = '\0';
        if (strcmp(src_low, text_low) == 0) {
            strncpy(output, pairs[p].tgt, output_size - 1);
            output[output_size - 1] = '\0';
            // free pairs
            for (size_t q = 0; q < pairs_len; q++) { free(pairs[q].src); free(pairs[q].tgt); }
            free(pairs);
            return 1;
        }
    }

    // Tokenize input and replace simple words, preserving punctuation and capitalization.
    // Try phrase lookup (current + next) and basic stemming for better coverage.
    char copy[4096];
    size_t out_off = 0;
    copy[0] = '\0';
    strncpy(copy, text, sizeof copy - 1);
    copy[sizeof copy - 1] = '\0';

    // Build helper to lookup a key (with case-insensitive compare)
    char *tokens[1024];
    int toks = 0;
    char *p = copy;
    while (*p) {
        // split by spaces (preserve punctuation inside tokens)
        char *next = p;
        while (*next && *next != ' ') next++;
        size_t len = next - p;
        tokens[toks] = malloc(len + 1);
        strncpy(tokens[toks], p, len);
        tokens[toks][len] = '\0';
        toks++;
        if (!*next) break;
        p = next + 1;
    }

    for (int ti = 0; ti < toks; ti++) {
        char *tok = tokens[ti];
        // identify leading/trailing non-alpha characters
        size_t len = strlen(tok);
        size_t start = 0;
        while (start < len && !isalpha((unsigned char)tok[start])) start++;
        size_t end = len;
        while (end > start && !isalpha((unsigned char)tok[end-1])) end--;

        char leading[64] = "";
        char trailing[64] = "";
        char core[256] = "";
        if (start > 0) {
            size_t n = start < sizeof leading ? start : sizeof leading - 1;
            memcpy(leading, tok, n);
            leading[n] = '\0';
        }
        if (end < len) {
            size_t n = len - end;
            if (n >= sizeof trailing) n = sizeof trailing - 1;
            memcpy(trailing, tok + end, n);
            trailing[n] = '\0';
        }
        if (end > start) {
            size_t n = end - start;
            if (n >= sizeof core) n = sizeof core - 1;
            memcpy(core, tok + start, n);
            core[n] = '\0';
        }

        // lowercase key for lookup
        char key[256];
        size_t ki = 0;
        for (ki = 0; ki < sizeof key - 1 && core[ki]; ki++) key[ki] = (char)tolower((unsigned char)core[ki]);
        key[ki] = '\0';

        const char *replacement = NULL;

        // 1) Try exact match
        for (size_t p = 0; p < pairs_len; p++) {
            char src_low[256];
            size_t klen = 0;
            for (klen = 0; klen < sizeof src_low - 1 && pairs[p].src[klen]; klen++) src_low[klen] = (char)tolower((unsigned char)pairs[p].src[klen]);
            src_low[klen] = '\0';
            if (strcmp(src_low, key) == 0) { replacement = pairs[p].tgt; break; }
        }

        // 2) Try simple stemming (ing, ed, s)
        if (!replacement) {
            const char *suffs[] = {"ing", "ed", "s", "es"};
            for (size_t si = 0; si < sizeof suffs/sizeof suffs[0] && !replacement; si++) {
                size_t sl = strlen(suffs[si]);
                size_t klen = strlen(key);
                if (klen > sl && strcmp(key + klen - sl, suffs[si]) == 0) {
                    char stem[256];
                    strncpy(stem, key, klen - sl);
                    stem[klen - sl] = '\0';
                    for (size_t p = 0; p < pairs_len; p++) {
                        char src_low[256];
                        size_t klen2 = 0;
                        for (klen2 = 0; klen2 < sizeof src_low - 1 && pairs[p].src[klen2]; klen2++) src_low[klen2] = (char)tolower((unsigned char)pairs[p].src[klen2]);
                        src_low[klen2] = '\0';
                        if (strcmp(src_low, stem) == 0) { replacement = pairs[p].tgt; break; }
                    }
                }
            }
        }

        // 3) Try two-word phrase (current + next) if available
        if (!replacement && ti + 1 < toks) {
            // build next core
            char *nexttok = tokens[ti+1];
            size_t nlen = strlen(nexttok);
            size_t nstart = 0; while (nstart < nlen && !isalpha((unsigned char)nexttok[nstart])) nstart++;
            size_t nend = nlen; while (nend > nstart && !isalpha((unsigned char)nexttok[nend-1])) nend--;
            char nextcore[256] = "";
            if (nend > nstart) {
                size_t n = nend - nstart; if (n >= sizeof nextcore) n = sizeof nextcore - 1;
                memcpy(nextcore, nexttok + nstart, n); nextcore[n] = '\0';
            }
            if (nextcore[0]) {
                char phrase[512]; snprintf(phrase, sizeof phrase, "%s %s", key, nextcore);
                for (size_t p = 0; p < pairs_len; p++) {
                    char src_low[512]; size_t kk = 0;
                    for (kk = 0; kk < sizeof src_low - 1 && pairs[p].src[kk]; kk++) src_low[kk] = (char)tolower((unsigned char)pairs[p].src[kk]);
                    src_low[kk] = '\0';
                    if (strcmp(src_low, phrase) == 0) { replacement = pairs[p].tgt; /* consume next token */ ti++; break; }
                }
            }
        }

        // 4) Fuzzy fallback: accept small edit-distance matches (helps with typos)
        if (!replacement) {
            int best_dist = 1000; size_t best_idx = (size_t)-1;
            for (size_t p = 0; p < pairs_len; p++) {
                char src_low[256]; size_t klen = 0;
                for (klen = 0; klen < sizeof src_low - 1 && pairs[p].src[klen]; klen++) src_low[klen] = (char)tolower((unsigned char)pairs[p].src[klen]);
                src_low[klen] = '\0';
                int d = levenshtein_distance(key, src_low);
                if (d < best_dist) { best_dist = d; best_idx = p; }
            }
            if (best_idx != (size_t)-1 && best_dist <= 1) {
                replacement = pairs[best_idx].tgt;
            }
        }

        char outcore[256];
        if (replacement) {
            // preserve capitalization of first letter
            strncpy(outcore, replacement, sizeof outcore - 1);
            outcore[sizeof outcore - 1] = '\0';
            if (core[0] && isupper((unsigned char)core[0]) && outcore[0]) {
                outcore[0] = (char)toupper((unsigned char)outcore[0]);
            }
        } else {
            strncpy(outcore, core, sizeof outcore - 1);
            outcore[sizeof outcore - 1] = '\0';
        }

        out_off += snprintf(output + out_off, output_size > out_off ? output_size - out_off : 0, "%s%s%s ", leading, outcore, trailing);

        free(tok);
    }
    // free tokens array memory
    for (int i = 0; i < toks; i++) free(tokens[i]);

    // trim trailing space
    if (out_off > 0 && out_off < output_size && output[out_off - 1] == ' ') output[out_off - 1] = '\0';

    // free pairs
    for (size_t p = 0; p < pairs_len; p++) {
        free(pairs[p].src);
        free(pairs[p].tgt);
    }
    free(pairs);

    // if nothing produced, fallback to stub
    if (output[0] == '\0') {
        if (snprintf(output, output_size,
                     "[demo %s] Traduction contextuelle: %s",
                     target_language,
                     text) < 0) {
            return 0;
        }
    }

    return 1;
}

static int execute_curl(const char *cmd, char *response_buf, size_t buf_size) {
    /* Prefer libcurl when available; otherwise fall back to system curl via popen */
#ifdef USE_LIBCURL
    CURL *curl = curl_easy_init();
    if (!curl) {
        snprintf(g_api_error, sizeof g_api_error, "libcurl init failed");
        return 0;
    }

    struct curl_slist *headers = NULL;
    /* The caller must have prepared full command as a curl invocation, but
       here we only support basic GET/POST via libcurl in higher-level code paths.
       For backward compatibility, keep this simple: run system curl if libcurl
       cannot be used to interpret the command string. */
    /* Fallback: call system curl */
    curl_easy_cleanup(curl);
    FILE *fp = popen(cmd, "r");
    if (fp == NULL) {
        snprintf(g_api_error, sizeof g_api_error, "popen failed: %s", strerror(errno));
        return 0;
    }

    size_t offset = 0;
    while (!feof(fp) && offset + 1024 < buf_size) {
        size_t r = fread(response_buf + offset, 1, buf_size - offset - 1, fp);
        if (r == 0) break;
        offset += r;
    }
    response_buf[offset] = '\0';
    pclose(fp);
    return 1;
#else
    FILE *fp = popen(cmd, "r");
    if (fp == NULL) {
        snprintf(g_api_error, sizeof g_api_error, "popen failed: %s", strerror(errno));
        return 0;
    }

    size_t offset = 0;
    while (!feof(fp) && offset + 1024 < buf_size) {
        size_t r = fread(response_buf + offset, 1, buf_size - offset - 1, fp);
        if (r == 0) break;
        offset += r;
    }
    response_buf[offset] = '\0';
    pclose(fp);
    return 1;
#endif
}

int fetch_translation(const char *text, const char *target_language, char *output, unsigned int output_size) {
    /* map_lang_code is defined at file scope */

    const char *api_mode = getenv("TRANSLATION_API_MODE");
    const char *dict_only = getenv("DICT_ONLY");
    const char *hf_key = getenv("HUGGINGFACE_API_KEY");
    const char *effective_mode = api_mode;
    if (dict_only && strcmp(dict_only, "1") == 0) {
        /* Force demo/local dictionary if DICT_ONLY is set */
        effective_mode = "demo";
        printf("[API] DICT_ONLY set: forcing demo/local dictionary mode\n");
    } else if (api_mode != NULL && hf_key != NULL && strcmp(api_mode, "demo") != 0) {
        effective_mode = "huggingface";
        printf("[API] Overriding mode to huggingface because HUGGINGFACE_API_KEY is set\n");
    }

    if (text == NULL || target_language == NULL || output == NULL || output_size == 0U) {
        return 0;
    }

    if (api_mode == NULL || strcmp(api_mode, "demo") == 0) {
        // Normalize target language to an ISO-like code when possible so
        // local dictionary entries using different names still match.
        const char *norm = map_lang_code(target_language);
        const char *use_lang = norm ? norm : target_language;
        return format_translation_demo(text, use_lang, output, output_size);
    }

    /* LibreTranslate provider support */
    if (strcmp(api_mode, "libre") == 0 || strcmp(api_mode, "libretranslate") == 0) {
        const char *url = getenv("LIBRETRANSLATE_URL");
        const char *key = getenv("LIBRETRANSLATE_KEY");
        if (!url) url = "https://libretranslate.de"; /* default public instance */

        const char *tgt_code = map_lang_code(target_language);
        if (!tgt_code) {
            /* If user provided an ISO code directly, try using it */
            if (strlen(target_language) <= 3) tgt_code = target_language; else tgt_code = "auto";
        }

        /* Build JSON payload */
        char payload[2048];
        if (key && key[0]) {
            snprintf(payload, sizeof payload, "{\"q\":%s,\"source\":\"auto\",\"target\":\"%s\",\"format\":\"text\",\"api_key\":\"%s\"}", cJSON_PrintUnformatted(cJSON_CreateString(text)), tgt_code, key);
        } else {
            snprintf(payload, sizeof payload, "{\"q\":%s,\"source\":\"auto\",\"target\":\"%s\",\"format\":\"text\"}", cJSON_PrintUnformatted(cJSON_CreateString(text)), tgt_code);
        }

        char cmd[4096];
        snprintf(cmd, sizeof cmd, "curl -s -X POST %s/translate -H \"Content-Type: application/json\" -d '%s'", url, payload);

        char response[65536];
        if (!execute_curl(cmd, response, sizeof response)) {
            snprintf(g_api_error, sizeof g_api_error, "LibreTranslate request failed: %s", response);
            return 0;
        }

        cJSON *res = cJSON_Parse(response);
        if (!res) { snprintf(g_api_error, sizeof g_api_error, "LibreTranslate JSON parse failed"); return 0; }
        cJSON *translated = cJSON_GetObjectItem(res, "translatedText");
        if (translated && cJSON_IsString(translated)) {
            strncpy(output, translated->valuestring, output_size - 1);
            output[output_size - 1] = '\0';
            cJSON_Delete(res);
            return 1;
        }
        cJSON_Delete(res);
        snprintf(g_api_error, sizeof g_api_error, "LibreTranslate returned no translatedText");
        return 0;
    }

    if (strcmp(effective_mode, "openai") == 0) {
        const char *api_key = getenv("OPENAI_API_KEY");
        if (api_key == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "OPENAI_API_KEY non configuree");
            return 0;
        }

        // Build request payload for OpenAI Chat Completions API using cJSON
        cJSON *root = cJSON_CreateObject();
        if (!root) return 0;
        const char *model_env = getenv("TRANSLATION_API_MODEL");
        const char *model_to_use = model_env ? model_env : "gpt-3.5-turbo";
        cJSON_AddStringToObject(root, "model", model_to_use);

        cJSON *messages = cJSON_CreateArray();
        cJSON_AddItemToObject(root, "messages", messages);

        cJSON *sys_msg = cJSON_CreateObject();
        cJSON_AddStringToObject(sys_msg, "role", "system");
        cJSON_AddStringToObject(sys_msg, "content", "You are a translation assistant. Provide only the translated text, preserving format, without any extra text.");
        cJSON_AddItemToArray(messages, sys_msg);

        cJSON *user_msg = cJSON_CreateObject();
        cJSON_AddStringToObject(user_msg, "role", "user");
        char prompt[2048];
        snprintf(prompt, sizeof prompt, "Translate the following text to %s: %s", target_language, text);
        cJSON_AddStringToObject(user_msg, "content", prompt);
        cJSON_AddItemToArray(messages, user_msg);

        cJSON_AddNumberToObject(root, "max_tokens", 1000);

        char *payload_str = cJSON_PrintUnformatted(root);
        cJSON_Delete(root);

        // Save payload for local debugging (does not include API key)
        FILE *dbg = fopen("data/last_openai_payload.json", "w");
        if (dbg) {
            fputs(payload_str, dbg);
            fclose(dbg);
        }

        if (!payload_str) return 0;

        // Write payload to a temporary file to prevent shell escaping and command length issues
        char temp_filename[128];
#ifdef _WIN32
        snprintf(temp_filename, sizeof temp_filename, "data/temp_payload.json");
#else
        snprintf(temp_filename, sizeof temp_filename, "/tmp/temp_payload.json");
#endif

        FILE *temp_f = fopen(temp_filename, "w");
        if (temp_f == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "Failed to create temp payload file");
            free(payload_str);
            return 0;
        }
        fputs(payload_str, temp_f);
        fclose(temp_f);
        free(payload_str);

        // Build curl command using the temp file (chat completions endpoint)
        char cmd[4096];
        char redacted_cmd[4096];
#ifdef _WIN32
        snprintf(cmd, sizeof cmd,
             "curl.exe -s -X POST https://api.openai.com/v1/chat/completions "
             "-H \"Authorization: Bearer %s\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             api_key, temp_filename);
        snprintf(redacted_cmd, sizeof redacted_cmd,
             "curl.exe -s -X POST https://api.openai.com/v1/chat/completions "
             "-H \"Authorization: Bearer REDACTED\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             temp_filename);
#else
        snprintf(cmd, sizeof cmd,
             "curl -s -X POST https://api.openai.com/v1/chat/completions "
             "-H \"Authorization: Bearer %s\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             api_key, temp_filename);
        snprintf(redacted_cmd, sizeof redacted_cmd,
             "curl -s -X POST https://api.openai.com/v1/chat/completions "
             "-H \"Authorization: Bearer REDACTED\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             temp_filename);
#endif

        // Save redacted curl command for debugging
        FILE *cf = fopen("data/last_openai_curl.txt", "w");
        if (cf) { fputs(redacted_cmd, cf); fclose(cf); }

        char response[65536];
        int exec_ok = execute_curl(cmd, response, sizeof response);
        remove(temp_filename); // clean up payload file immediately

        if (!exec_ok) return 0;

        // Parse response using cJSON (chat completions format)
        cJSON *res_root = cJSON_Parse(response);
        if (!res_root) {
            snprintf(g_api_error, sizeof g_api_error, "JSON parse error from API. Response was: %.128s", response);
            return 0;
        }

        cJSON *error_node = cJSON_GetObjectItem(res_root, "error");
        if (error_node) {
            cJSON *err_msg = cJSON_GetObjectItem(error_node, "message");
            snprintf(g_api_error, sizeof g_api_error, "API Error: %s", err_msg ? err_msg->valuestring : "Unknown error");
            cJSON_Delete(res_root);
            return 0;
        }

        cJSON *choices = cJSON_GetObjectItem(res_root, "choices");
        if (!choices || !cJSON_IsArray(choices) || cJSON_GetArraySize(choices) == 0) {
            snprintf(g_api_error, sizeof g_api_error, "Invalid API response structure (no choices)");
            cJSON_Delete(res_root);
            return 0;
        }

        cJSON *first_choice = cJSON_GetArrayItem(choices, 0);
        cJSON *message = cJSON_GetObjectItem(first_choice, "message");
        if (!message) {
            snprintf(g_api_error, sizeof g_api_error, "Invalid API response structure (no message)");
            cJSON_Delete(res_root);
            return 0;
        }

        cJSON *content = cJSON_GetObjectItem(message, "content");
        if (!content || !cJSON_IsString(content)) {
            snprintf(g_api_error, sizeof g_api_error, "Invalid API response structure (no content string)");
            cJSON_Delete(res_root);
            return 0;
        }

        strncpy(output, content->valuestring, output_size - 1);
        output[output_size - 1] = '\0';

        cJSON_Delete(res_root);
        return 1;
    }

    if (strcmp(effective_mode, "gemini") == 0) {
        const char *gemini_key = getenv("GEMINI_API_KEY");
        if (gemini_key == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "GEMINI_API_KEY non configuree");
            return 0;
        }

        // Build Gemini payload using cJSON
        cJSON *root = cJSON_CreateObject();
        if (!root) return 0;

        cJSON *contents = cJSON_CreateArray();
        cJSON_AddItemToObject(root, "contents", contents);

        cJSON *content_node = cJSON_CreateObject();
        cJSON_AddItemToArray(contents, content_node);

        cJSON *parts = cJSON_CreateArray();
        cJSON_AddItemToObject(content_node, "parts", parts);

        cJSON *part_node = cJSON_CreateObject();
        cJSON_AddItemToArray(parts, part_node);

        char prompt[2048];
        snprintf(prompt, sizeof prompt,
             "You are a translation assistant. Translate the following text to %s. "
             "Provide ONLY the translated text without any explanations. Text to translate: %s",
             target_language, text);
        cJSON_AddStringToObject(part_node, "text", prompt);

        char *payload_str = cJSON_PrintUnformatted(root);
        cJSON_Delete(root);

        if (!payload_str) return 0;

        // Write payload to temp file
        char temp_filename[128];
#ifdef _WIN32
        snprintf(temp_filename, sizeof temp_filename, "data/temp_payload.json");
#else
        snprintf(temp_filename, sizeof temp_filename, "/tmp/temp_payload.json");
#endif

        FILE *temp_f = fopen(temp_filename, "w");
        if (temp_f == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "Failed to create temp payload file");
            free(payload_str);
            return 0;
        }
        fputs(payload_str, temp_f);
        fclose(temp_f);
        free(payload_str);

        // Build curl command for Gemini API
        char cmd[4096];
        char redacted_cmd[4096];
    #ifdef _WIN32
        snprintf(cmd, sizeof cmd,
             "curl.exe -s -X POST \"https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=%s\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             gemini_key, temp_filename);
        snprintf(redacted_cmd, sizeof redacted_cmd,
             "curl.exe -s -X POST \"https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=REDACTED\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             temp_filename);
    #else
        snprintf(cmd, sizeof cmd,
             "curl -s -X POST \"https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=%s\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             gemini_key, temp_filename);
        snprintf(redacted_cmd, sizeof redacted_cmd,
             "curl -s -X POST \"https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=REDACTED\" "
             "-H \"Content-Type: application/json\" "
             "-d @%s",
             temp_filename);
    #endif

        FILE *cf = fopen("data/last_gemini_curl.txt", "w");
        if (cf) { fputs(redacted_cmd, cf); fclose(cf); }

        char response[65536];
        int exec_ok = execute_curl(cmd, response, sizeof response);
        remove(temp_filename); // clean up payload file immediately

        if (!exec_ok) return 0;

        // Parse response using cJSON
        cJSON *res_root = cJSON_Parse(response);
        if (!res_root) {
            snprintf(g_api_error, sizeof g_api_error, "JSON parse error from Gemini API. Response was: %.128s", response);
            return 0;
        }

        cJSON *candidates = cJSON_GetObjectItem(res_root, "candidates");
        if (!candidates || cJSON_GetArraySize(candidates) == 0) {
            cJSON *error = cJSON_GetObjectItem(res_root, "error");
            if (error) {
                cJSON *msg = cJSON_GetObjectItem(error, "message");
                snprintf(g_api_error, sizeof g_api_error, "Gemini API Error: %s", msg ? msg->valuestring : "Unknown error");
            } else {
                snprintf(g_api_error, sizeof g_api_error, "Gemini returned no candidates. Raw response: %.128s", response);
            }
            cJSON_Delete(res_root);
            return 0;
        }

        cJSON *candidate = cJSON_GetArrayItem(candidates, 0);
        cJSON *cand_content = cJSON_GetObjectItem(candidate, "content");
        if (!cand_content) {
            snprintf(g_api_error, sizeof g_api_error, "Gemini candidate content missing");
            cJSON_Delete(res_root);
            return 0;
        }

        cJSON *cand_parts = cJSON_GetObjectItem(cand_content, "parts");
        if (!cand_parts || cJSON_GetArraySize(cand_parts) == 0) {
            snprintf(g_api_error, sizeof g_api_error, "Gemini candidate content parts missing");
            cJSON_Delete(res_root);
            return 0;
        }

        cJSON *first_part = cJSON_GetArrayItem(cand_parts, 0);
        cJSON *text_val = cJSON_GetObjectItem(first_part, "text");
        if (!text_val || !cJSON_IsString(text_val)) {
            snprintf(g_api_error, sizeof g_api_error, "Gemini text result is missing or invalid");
            cJSON_Delete(res_root);
            return 0;
        }

        strncpy(output, text_val->valuestring, output_size - 1);
        output[output_size - 1] = '\0';

        cJSON_Delete(res_root);
        return 1;
    }

    if (strcmp(effective_mode, "huggingface") == 0) {
        const char *hf_key = getenv("HUGGINGFACE_API_KEY");
        if (hf_key == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "HUGGINGFACE_API_KEY non configuree");
            return 0;
        }

        const char *hf_model_env = getenv("TRANSLATION_HF_MODEL");
        const char *hf_model = hf_model_env ? hf_model_env : "Helsinki-NLP/opus-mt-en-fr";

        cJSON *root = cJSON_CreateObject();
        if (!root) return 0;
        cJSON_AddStringToObject(root, "inputs", text);

        char *payload_str = cJSON_PrintUnformatted(root);
        cJSON_Delete(root);
        if (!payload_str) return 0;

        char temp_filename[128];
#ifdef _WIN32
        snprintf(temp_filename, sizeof temp_filename, "data/temp_payload.json");
#else
        snprintf(temp_filename, sizeof temp_filename, "/tmp/temp_payload.json");
#endif
        FILE *temp_f = fopen(temp_filename, "w");
        if (temp_f == NULL) {
            snprintf(g_api_error, sizeof g_api_error, "Failed to create temp payload file");
            free(payload_str);
            return 0;
        }
        fputs(payload_str, temp_f);
        fclose(temp_f);
        free(payload_str);

        char cmd[4096];
        char redacted_cmd[4096];
#ifdef _WIN32
           snprintf(cmd, sizeof cmd,
               "curl.exe -s -X POST \"https://api-inference.huggingface.co/models/%s\" -H \"Authorization: Bearer %s\" -H \"Content-Type: application/json\" -d @%s 2>&1",
               hf_model, hf_key, temp_filename);
        snprintf(redacted_cmd, sizeof redacted_cmd,
             "curl.exe -s -X POST \"https://api-inference.huggingface.co/models/%s\" -H \"Authorization: Bearer REDACTED\" -H \"Content-Type: application/json\" -d @%s",
             hf_model, temp_filename);
#else
           snprintf(cmd, sizeof cmd,
               "curl -s -X POST \"https://api-inference.huggingface.co/models/%s\" -H \"Authorization: Bearer %s\" -H \"Content-Type: application/json\" -d @%s 2>&1",
               hf_model, hf_key, temp_filename);
        snprintf(redacted_cmd, sizeof redacted_cmd,
             "curl -s -X POST \"https://api-inference.huggingface.co/models/%s\" -H \"Authorization: Bearer REDACTED\" -H \"Content-Type: application/json\" -d @%s",
             hf_model, temp_filename);
#endif

        FILE *cf = fopen("data/last_hf_curl.txt", "w");
        if (cf) { fputs(redacted_cmd, cf); fclose(cf); }

        char response[131072];
        int exec_ok = execute_curl(cmd, response, sizeof response);
        // Save raw response for debugging
        FILE *rf = fopen("data/last_hf_response.json", "w");
        if (rf) { fputs(response, rf); fclose(rf); }
        remove(temp_filename);
        if (!exec_ok) return 0;

        // Try to parse JSON response
        cJSON *res_root = cJSON_Parse(response);
        if (res_root) {
            // If array, take first element
            if (cJSON_IsArray(res_root) && cJSON_GetArraySize(res_root) > 0) {
                cJSON *first = cJSON_GetArrayItem(res_root, 0);
                if (first) {
                    cJSON *t = cJSON_GetObjectItem(first, "translation_text");
                    if (!t) t = cJSON_GetObjectItem(first, "generated_text");
                    if (t && cJSON_IsString(t)) {
                        strncpy(output, t->valuestring, output_size - 1);
                        output[output_size - 1] = '\0';
                        cJSON_Delete(res_root);
                        return 1;
                    }
                }
            }

            // If object with key
            cJSON *t1 = cJSON_GetObjectItem(res_root, "translation_text");
            if (!t1) t1 = cJSON_GetObjectItem(res_root, "generated_text");
            if (t1 && cJSON_IsString(t1)) {
                strncpy(output, t1->valuestring, output_size - 1);
                output[output_size - 1] = '\0';
                cJSON_Delete(res_root);
                return 1;
            }

            cJSON_Delete(res_root);
        }

        // Fallback: copy raw response (trim)
        size_t rlen = strlen(response);
        if (rlen >= output_size) rlen = output_size - 1;
        memcpy(output, response, rlen);
        output[rlen] = '\0';
        return 1;
    }

    

    snprintf(g_api_error, sizeof g_api_error, "Mode API inconnu: %s", api_mode);
    return 0;
}
