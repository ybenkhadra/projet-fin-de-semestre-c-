#include "api_client.h"
#include "storage.h"
#include "translator.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

static double g_last_confidence = 0.0;

static int is_likely_ascii(const char *s) {
    if (!s) return 0;
    for (size_t i = 0; s[i]; i++) {
        if ((unsigned char)s[i] >= 0x80) return 0;
    }
    return 1;
}

double get_last_translation_confidence(void) {
    return g_last_confidence;
}

int translate_text(const char *text, const char *target_language, char *output, unsigned int output_size) {
    int success;

    if (output == NULL || text == NULL || target_language == NULL) {
        return 0;
    }

    if (text[0] == '\0' || target_language[0] == '\0') {
        return 0;
    }

    /* reset last confidence */
    g_last_confidence = 0.0;

    success = fetch_translation(text, target_language, output, output_size);
    if (!success) {
        fprintf(stderr, "Translation failed: %s\n", get_api_error());
        return 0;
    }

    /* Perform a simple back-translation check when input is likely ASCII (English).
       We back-translate to English and compute word-overlap as a crude confidence. */
    if (is_likely_ascii(text)) {
        char back[1024] = {0};
        if (fetch_translation(output, "anglais", back, sizeof back)) {
            /* compute simple token overlap */
            char copy_orig[1024];
            char copy_back[1024];
            strncpy(copy_orig, text, sizeof copy_orig - 1);
            strncpy(copy_back, back, sizeof copy_back - 1);
            copy_orig[sizeof copy_orig - 1] = '\0';
            copy_back[sizeof copy_back - 1] = '\0';

            /* lowercase */
            for (size_t i = 0; copy_orig[i]; i++) copy_orig[i] = (char)tolower((unsigned char)copy_orig[i]);
            for (size_t i = 0; copy_back[i]; i++) copy_back[i] = (char)tolower((unsigned char)copy_back[i]);

            /* token lists */
            char *tok_o = strtok(copy_orig, " \t\n\r.,;:!\"'()-");
            size_t orig_count = 0, match_count = 0;
            while (tok_o) {
                orig_count++;
                /* scan back tokens for match */
                char bcopy[1024];
                strncpy(bcopy, copy_back, sizeof bcopy - 1);
                bcopy[sizeof bcopy - 1] = '\0';
                char *tok_b = strtok(bcopy, " \t\n\r.,;:!\"'()-");
                int found = 0;
                while (tok_b) {
                    if (strcmp(tok_o, tok_b) == 0) { found = 1; break; }
                    tok_b = strtok(NULL, " \t\n\r.,;:!\"'()-");
                }
                if (found) match_count++;
                tok_o = strtok(NULL, " \t\n\r.,;:!\"'()-");
            }
            if (orig_count > 0) {
                g_last_confidence = (double)match_count / (double)orig_count;
            } else {
                g_last_confidence = 0.0;
            }
        }
    }

    success = save_translation_history(text, target_language, output);
    if (!success) {
        fprintf(stderr, "Failed to save to database\n");
        return 0;
    }

    /* Optional auto-learning: extract simple aligned word pairs and add to vocabulary
       Controlled by env var AUTO_LEARN=1 or via CLI flag that sets the env var. */
    const char *auto_learn = getenv("AUTO_LEARN");
    if (auto_learn && strcmp(auto_learn, "1") == 0) {
        /* crude tokenization by spaces, align by position */
        char srccpy[1024];
        char tgtcpy[1024];
        strncpy(srccpy, text, sizeof srccpy - 1);
        strncpy(tgtcpy, output, sizeof tgtcpy - 1);
        srccpy[sizeof srccpy - 1] = '\0';
        tgtcpy[sizeof tgtcpy - 1] = '\0';

        /* simple split into tokens */
        char *s_tok = strtok(srccpy, " \t\n\r.,;:!\"'()-");
        char *t_tok = strtok(tgtcpy, " \t\n\r.,;:!\"'()-");
        while (s_tok && t_tok) {
            /* lowercase copies */
            char s_low[256];
            char t_low[256];
            size_t i;
            for (i = 0; i + 1 < sizeof s_low && s_tok[i]; i++) s_low[i] = (char)tolower((unsigned char)s_tok[i]);
            s_low[i] = '\0';
            for (i = 0; i + 1 < sizeof t_low && t_tok[i]; i++) t_low[i] = (char)tolower((unsigned char)t_tok[i]);
            t_low[i] = '\0';

            /* only add if not present already */
            char existing[256];
            if (!local_dictionary_lookup(s_low, target_language, existing, sizeof existing)) {
                add_vocabulary(s_low, t_low);
            }

            s_tok = strtok(NULL, " \t\n\r.,;:!\"'()-");
            t_tok = strtok(NULL, " \t\n\r.,;:!\"'()-");
        }
    }

    return 1;
}
