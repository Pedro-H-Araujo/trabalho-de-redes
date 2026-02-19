CC = gcc
CFLAGS = -Wall -Wextra -I./include -g
LDFLAGS = -lm

SRC_DIR = src
INC_DIR = include
BIN_DIR = bin
OBJ_DIR = obj

SENDER_SRC = $(SRC_DIR)/sender.c $(SRC_DIR)/protocol.c $(SRC_DIR)/utils.c
RECEIVER_SRC = $(SRC_DIR)/receiver.c $(SRC_DIR)/protocol.c $(SRC_DIR)/utils.c $(SRC_DIR)/loss_model.c

SENDER_OBJ = $(SENDER_SRC:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)
RECEIVER_OBJ = $(RECEIVER_SRC:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)

all: directories $(BIN_DIR)/sender $(BIN_DIR)/receiver

directories:
	@mkdir -p $(BIN_DIR) $(OBJ_DIR)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BIN_DIR)/sender: $(SENDER_OBJ)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/receiver: $(RECEIVER_OBJ)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)

.PHONY: all clean directories
