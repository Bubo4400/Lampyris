CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=gnu11
LDLIBS  := -lraylib -lm

BUILD   := build
SRC     := $(wildcard src/*.c)
CORE    := $(filter-out src/main.c src/render.c,$(SRC))   # no drawing code

GAME_OBJ  := $(SRC:src/%.c=$(BUILD)/%.o)
CORE_OBJ  := $(CORE:src/%.c=$(BUILD)/%.o)

.PHONY: all run train compare gifs clean

all: $(BUILD)/lampyris $(BUILD)/train $(BUILD)/compare

$(BUILD)/lampyris: $(GAME_OBJ)
	$(CC) $^ -o $@ $(LDLIBS)

$(BUILD)/train: $(BUILD)/tools_train.o $(CORE_OBJ)
	$(CC) $^ -o $@ $(LDLIBS)

$(BUILD)/compare: $(BUILD)/tools_compare.o $(CORE_OBJ)
	$(CC) $^ -o $@ $(LDLIBS)

$(BUILD)/record: $(BUILD)/tools_record.o $(filter-out $(BUILD)/main.o,$(GAME_OBJ))
	$(CC) $^ -o $@ $(LDLIBS)

$(BUILD)/%.o: src/%.c src/*.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/tools_%.o: tools/%.c src/*.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

run: $(BUILD)/lampyris
	./$(BUILD)/lampyris

train: $(BUILD)/train
	./$(BUILD)/train $(MAP) $(EPOCHS) $(MODE) $(OVERLAP)

# make compare FILES="results/a.csv results/b.csv"
compare: $(BUILD)/compare
	./$(BUILD)/compare $(FILES)

# remake the README GIFs (docs/media/*.gif); needs ffmpeg and a display
gifs:
	./tools/make_gifs.sh

clean:
	rm -rf $(BUILD)
