#ifndef TRANSLATOR_H
#define TRANSLATOR_H

#include "translation_common.h"

int translate_text(const char *text, const char *target_language, char *output, unsigned int output_size);

/* Returns last translation confidence (0.0 - 1.0) computed via optional back-translation */
double get_last_translation_confidence(void);

/* Learned vocabulary pairs from last translation (auto-learn) */
int get_last_learned_count(void);
const char *get_last_learned_pair(int idx); /* returns "source\ttarget" */

/* Simple language detection (heuristic) - writes human readable name to out */
const char *detect_language_simple(const char *text, char *out, unsigned int out_size);

#endif
