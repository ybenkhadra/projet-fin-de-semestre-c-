CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Iinclude
LDFLAGS =

BIN_DIR = bin
DATA_DIR = data
TARGET = $(BIN_DIR)/app
TEST_TARGET = $(BIN_DIR)/test

SQLITE_OBJ = $(BIN_DIR)/sqlite3.o

SRC = src/main.c src/app.c src/translator.c src/api_client.c src/storage.c src/cJSON.c src/local_dictionary.c
TEST_SRC = tests/test_translation.c src/translator.c src/api_client.c src/storage.c src/cJSON.c src/local_dictionary.c

ifeq ($(OS),Windows_NT)
    TARGET := $(BIN_DIR)/app.exe
    TEST_TARGET := $(BIN_DIR)/test.exe
    LDFLAGS += -static-libgcc
    RM = cmd /C "if exist $(BIN_DIR) rmdir /S /Q $(BIN_DIR)"
    MKDIR_BIN = cmd /C "if not exist $(BIN_DIR) mkdir $(BIN_DIR)"
    MKDIR_DATA = cmd /C "if not exist $(DATA_DIR) mkdir $(DATA_DIR)"
else
    LDFLAGS += -lpthread -ldl
    LDFLAGS += -lcurl
    RM = rm -rf $(BIN_DIR)
    MKDIR_BIN = mkdir -p $(BIN_DIR)
    MKDIR_DATA = mkdir -p $(DATA_DIR)
endif

all: $(DATA_DIR) $(TARGET)

$(BIN_DIR):
	$(MKDIR_BIN)

$(DATA_DIR):
	$(MKDIR_DATA)

$(SQLITE_OBJ): src/sqlite3.c | $(BIN_DIR)
	$(CC) -std=c11 -O2 -D_WIN32_WINNT=0x0600 -Iinclude -c src/sqlite3.c -o $(SQLITE_OBJ)

$(TARGET): $(BIN_DIR) $(SQLITE_OBJ) $(SRC)
	$(CC) $(CFLAGS) $(SRC) $(SQLITE_OBJ) -o $(TARGET) $(LDFLAGS)

test: $(BIN_DIR) $(TEST_TARGET)
	$(TEST_TARGET)

$(TEST_TARGET): $(BIN_DIR) $(SQLITE_OBJ) $(TEST_SRC)
	$(CC) $(CFLAGS) $(TEST_SRC) $(SQLITE_OBJ) -o $(TEST_TARGET) $(LDFLAGS)

clean:
	$(RM)

.PHONY: all clean test

