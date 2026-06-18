#ifndef TRANSLATOR_H
#define TRANSLATOR_H

#include "translation_common.h"

int translate_text(const char *text, const char *target_language, char *output, unsigned int output_size);

/* Returns last translation confidence (0.0 - 1.0) computed via optional back-translation */
double get_last_translation_confidence(void);

#endif
