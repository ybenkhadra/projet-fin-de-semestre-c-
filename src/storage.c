#include "storage.h"
#include "sqlite3.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static sqlite3 *g_db = NULL;

static void write_escaped_csv_field(FILE *f, const char *str) {
    if (str == NULL) {
        fprintf(f, "\"\"");
        return;
    }
    fprintf(f, "\"");
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] == '"') {
            fprintf(f, "\"\"");
        } else {
            fprintf(f, "%c", str[i]);
        }
    }
    fprintf(f, "\"");
}

int init_database(void) {
    if (g_db != NULL) {
        return 1;
    }

    int rc = sqlite3_open("data/local.db", &g_db);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to open database: %s\n", sqlite3_errmsg(g_db));
        g_db = NULL;
        return 0;
    }

    // Enable foreign keys
    sqlite3_exec(g_db, "PRAGMA foreign_keys = ON;", NULL, NULL, NULL);
    // Check for old schema and migrate if necessary (remove `style` column)
    const char *pr = "PRAGMA table_info(translations);";
    sqlite3_stmt *pstmt;
    int has_style = 0;
    rc = sqlite3_prepare_v2(g_db, pr, -1, &pstmt, NULL);
    if (rc == SQLITE_OK) {
        while (sqlite3_step(pstmt) == SQLITE_ROW) {
            const unsigned char *colname = sqlite3_column_text(pstmt, 1);
            if (colname && strcmp((const char *)colname, "style") == 0) {
                has_style = 1;
                break;
            }
        }
        sqlite3_finalize(pstmt);
    }

    if (has_style) {
        // Perform migration: create new table without `style`, copy data, replace
        const char *migrate_sqls =
            "BEGIN TRANSACTION;"
            "CREATE TABLE IF NOT EXISTS translations_new ("
            "    id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "    source_text TEXT NOT NULL,"
            "    target_language TEXT NOT NULL,"
            "    translated_text TEXT NOT NULL,"
            "    timestamp DATETIME DEFAULT CURRENT_TIMESTAMP"
            ");"
            "INSERT INTO translations_new (id, source_text, target_language, translated_text, timestamp)"
            " SELECT id, source_text, target_language, translated_text, timestamp FROM translations;"
            "DROP TABLE translations;"
            "ALTER TABLE translations_new RENAME TO translations;"
            "COMMIT;";

        char *err = NULL;
        rc = sqlite3_exec(g_db, migrate_sqls, NULL, NULL, &err);
        if (rc != SQLITE_OK) {
            fprintf(stderr, "[DB] Migration failed: %s\n", err ? err : "unknown");
            if (err) sqlite3_free(err);
            sqlite3_close(g_db);
            g_db = NULL;
            return 0;
        }
    }

    // Schema definition (without style column)
    const char *schema =
        "CREATE TABLE IF NOT EXISTS translations ("
        "    id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "    source_text TEXT NOT NULL,"
        "    target_language TEXT NOT NULL,"
        "    translated_text TEXT NOT NULL,"
        "    timestamp DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");"
        "CREATE TABLE IF NOT EXISTS vocabulary ("
        "    id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "    source_word TEXT UNIQUE NOT NULL,"
        "    target_word TEXT NOT NULL,"
        "    frequency INTEGER DEFAULT 1,"
        "    last_used DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_translations_language ON translations(target_language);"
        "CREATE INDEX IF NOT EXISTS idx_vocabulary_source ON vocabulary(source_word);";

    char *err_msg = NULL;
    rc = sqlite3_exec(g_db, schema, NULL, NULL, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Schema creation failed: %s\n", err_msg);
        sqlite3_free(err_msg);
        sqlite3_close(g_db);
        g_db = NULL;
        return 0;
    }

    printf("[DB] Database initialized (SQLite3 local.db)\n");
    return 1;
}

int save_translation_history(const char *source_text, const char *target_language, const char *translated_text) {
    if (g_db == NULL || source_text == NULL || target_language == NULL || translated_text == NULL) {
        return 0;
    }

    const char *sql = "INSERT INTO translations (source_text, target_language, translated_text) VALUES (?, ?, ?);";
    sqlite3_stmt *stmt;
    int rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to prepare insert statement: %s\n", sqlite3_errmsg(g_db));
        return 0;
    }

    sqlite3_bind_text(stmt, 1, source_text, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, target_language, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, translated_text, -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? 1 : 0;
}

int add_vocabulary(const char *source_word, const char *target_word) {
    if (g_db == NULL || source_word == NULL || target_word == NULL) {
        return 0;
    }

    const char *sql =
        "INSERT INTO vocabulary (source_word, target_word, frequency) VALUES (?, ?, 1) "
        "ON CONFLICT(source_word) DO UPDATE SET frequency = frequency + 1, last_used = CURRENT_TIMESTAMP;";

    sqlite3_stmt *stmt;
    int rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to prepare vocabulary insert: %s\n", sqlite3_errmsg(g_db));
        return 0;
    }

    sqlite3_bind_text(stmt, 1, source_word, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, target_word, -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? 1 : 0;
}

int show_translation_history(void) {
    if (g_db == NULL) {
        puts("Aucune base de donnees disponible.");
        return 0;
    }

    const char *sql = "SELECT timestamp, source_text, target_language, translated_text FROM translations ORDER BY timestamp DESC;";
    sqlite3_stmt *stmt;
    int rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to query history: %s\n", sqlite3_errmsg(g_db));
        return 0;
    }

    int count = 0;
    puts("\n=== Historique des traductions ===");
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *ts = (const char *)sqlite3_column_text(stmt, 0);
        const char *src = (const char *)sqlite3_column_text(stmt, 1);
        const char *tgt = (const char *)sqlite3_column_text(stmt, 2);
        const char *res = (const char *)sqlite3_column_text(stmt, 3);

        printf("%d. [%s] %s -> %s: %s\n", ++count, ts ? ts : "", src ? src : "", tgt ? tgt : "", res ? res : "");
    }
    sqlite3_finalize(stmt);

    if (count == 0) {
        puts("Aucun historique disponible.");
        return 0;
    }

    return 1;
}

int clear_translation_history(void) {
    if (g_db == NULL) {
        return 0;
    }

    char *err_msg = NULL;
    int rc1 = sqlite3_exec(g_db, "DELETE FROM translations;", NULL, NULL, &err_msg);
    if (rc1 != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to clear translations: %s\n", err_msg);
        sqlite3_free(err_msg);
        return 0;
    }

    int rc2 = sqlite3_exec(g_db, "DELETE FROM vocabulary;", NULL, NULL, &err_msg);
    if (rc2 != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to clear vocabulary: %s\n", err_msg);
        sqlite3_free(err_msg);
        return 0;
    }

    puts("Historique des traductions et vocabulaire supprimes.");
    return 1;
}

int search_translation_history(const char *language) {
    if (g_db == NULL || language == NULL || language[0] == '\0') {
        return 0;
    }

    const char *sql = "SELECT timestamp, source_text, target_language, translated_text FROM translations WHERE target_language LIKE ? ORDER BY timestamp DESC;";
    sqlite3_stmt *stmt;
    int rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Failed to prepare search: %s\n", sqlite3_errmsg(g_db));
        return 0;
    }

    char pattern[128];
    snprintf(pattern, sizeof pattern, "%%%s%%", language);
    sqlite3_bind_text(stmt, 1, pattern, -1, SQLITE_TRANSIENT);

    int count = 0;
    printf("\n=== Recherche: %s ===\n", language);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *ts = (const char *)sqlite3_column_text(stmt, 0);
        const char *src = (const char *)sqlite3_column_text(stmt, 1);
        const char *tgt = (const char *)sqlite3_column_text(stmt, 2);
        const char *res = (const char *)sqlite3_column_text(stmt, 3);

        printf("%d. [%s] %s -> %s: %s\n", ++count, ts ? ts : "", src ? src : "", tgt ? tgt : "", res ? res : "");
    }
    sqlite3_finalize(stmt);

    if (count == 0) {
        printf("Aucune traduction trouvee pour '%s'.\n", language);
        return 0;
    }

    return 1;
}

int export_translation_history_csv(void) {
    if (g_db == NULL) {
        return 0;
    }

    FILE *f = fopen("data/export_translations.csv", "w");
    if (f == NULL) {
        fprintf(stderr, "[DB] Failed to create CSV file\n");
        return 0;
    }

    fprintf(f, "timestamp,source,target,result\n");

    const char *sql = "SELECT timestamp, source_text, target_language, translated_text FROM translations ORDER BY timestamp ASC;";
    sqlite3_stmt *stmt;
    int rc = sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL);
    int count = 0;

    if (rc == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *ts = (const char *)sqlite3_column_text(stmt, 0);
            const char *src = (const char *)sqlite3_column_text(stmt, 1);
            const char *tgt = (const char *)sqlite3_column_text(stmt, 2);
            const char *res = (const char *)sqlite3_column_text(stmt, 3);

            fprintf(f, "%s,", ts ? ts : "");
            write_escaped_csv_field(f, src);
            fprintf(f, ",");
            write_escaped_csv_field(f, tgt);
            fprintf(f, ",");
            write_escaped_csv_field(f, res);
            fprintf(f, "\n");

            count++;
        }
        sqlite3_finalize(stmt);
    } else {
        fprintf(stderr, "[DB] Failed to query for CSV export: %s\n", sqlite3_errmsg(g_db));
        fclose(f);
        return 0;
    }

    fclose(f);
    printf("Export CSV complete: %d entrees dans data/export_translations.csv\n", count);
    return 1;
}

int close_database(void) {
    if (g_db != NULL) {
        sqlite3_close(g_db);
        g_db = NULL;
        printf("[DB] Database closed\n");
    }
    return 1;
}
