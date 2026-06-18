#include <stdio.h>
#include <string.h>

#include "api_client.h"
#include "translator.h"
#include "storage.h"
#include "translation_common.h"

int test_translate_text(void) {
    char output[512];
    int result;

    if (!init_database()) {
        fprintf(stderr, "test_translate_text FAILED: init_database failed\n");
        return 0;
    }

    result = translate_text("Hello world", "francais", output, sizeof output);
    if (!result) {
        fprintf(stderr, "test_translate_text FAILED: translate_text returned 0\n");
        close_database();
        return 0;
    }

    if (strlen(output) == 0) {
        fprintf(stderr, "test_translate_text FAILED: output is empty\n");
        return 0;
    }

    printf("test_translate_text PASSED: output = %s\n", output);
    close_database();
    return 1;
}

// style names removed

int test_storage_persistence(void) {
    int result;

    result = init_database();
    if (!result) {
        fprintf(stderr, "test_storage_persistence FAILED: init_database returned 0\n");
        return 0;
    }

    result = save_translation_history("Test", "spanish", "Prueba");
    if (!result) {
        fprintf(stderr, "test_storage_persistence FAILED: save_translation_history returned 0\n");
        close_database();
        return 0;
    }

    result = add_vocabulary("dog", "perro");
    if (!result) {
        fprintf(stderr, "test_storage_persistence FAILED: add_vocabulary returned 0\n");
        close_database();
        return 0;
    }

    close_database();
    printf("test_storage_persistence PASSED\n");
    return 1;
}

int test_api_initialization(void) {
    int result;

    result = init_api_client();
    if (!result) {
        fprintf(stderr, "test_api_initialization FAILED: init_api_client returned 0\n");
        return 0;
    }

    printf("test_api_initialization PASSED\n");
    return 1;
}

int test_empty_translation(void) {
    char output[512];
    int result;

    result = translate_text("", "francais", output, sizeof output);
    if (result) {
        fprintf(stderr, "test_empty_translation FAILED: should reject empty text\n");
        return 0;
    }

    printf("test_empty_translation PASSED (correctly rejected empty text)\n");
    return 1;
}

int test_local_dictionary_lookup(void) {
    char out[128];
    int res = local_dictionary_lookup("hello", "francais", out, sizeof out);
    if (!res) {
        fprintf(stderr, "test_local_dictionary_lookup FAILED: lookup returned 0\n");
        return 0;
    }
    if (strcmp(out, "bonjour") != 0) {
        fprintf(stderr, "test_local_dictionary_lookup FAILED: expected 'bonjour', got '%s'\n", out);
        return 0;
    }
    printf("test_local_dictionary_lookup PASSED: hello -> %s\n", out);
    return 1;
}

int main(void) {
    int passed = 0;
    int total = 0;

    total++;
    if (test_translate_text()) {
        passed++;
    }

    // style-name tests removed

    total++;
    if (test_storage_persistence()) {
        passed++;
    }

    total++;
    if (test_api_initialization()) {
        passed++;
    }

    total++;
    if (test_empty_translation()) {
        passed++;
    }

    total++;
    if (test_local_dictionary_lookup()) {
        passed++;
    }

    printf("\n=== Test Results ===\n");
    printf("Passed: %d / %d\n", passed, total);

    return passed == total ? 0 : 1;
}
