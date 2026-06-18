#ifndef TRANSLATION_COMMON_H
#define TRANSLATION_COMMON_H

// Styles removed: translations are plain text only now.

// Lookup a single source word for a given target language in local dictionary and vocabulary.
// Returns 1 and writes the target into `out` on success, 0 if not found or on error.
int local_dictionary_lookup(const char *source, const char *target_language, char *out, unsigned int out_size);

#endif
