# Build the recompiled game (both CPUs) + runtime (Linux / MSYS2 MinGW on Windows).
#   GEN  = generated ARM9 C (recomp/build.py)     GEN7 = generated ARM7 C (recomp/arm7.py)
#   FRONTEND = none (headless: tests, frame dumps, scripted input) or sdl (window)
GEN ?= build/gen
GEN7 ?= build/gen7
CC ?= gcc
CFLAGS ?= -O1 -g -w
OBJ ?= build/obj
FRONTEND ?= none
OUT ?= dqiv

# Same results on every CPU: plain char signed, no fused multiply-add.
PORTABLE ?= -fsigned-char -ffp-contract=off
ifeq ($(shell uname -s),Darwin)
PORTABLE += -D_XOPEN_SOURCE=700 -D_DARWIN_C_SOURCE
endif

RT = $(filter-out runtime/frontend_%.c runtime/stub_runtime.c,$(wildcard runtime/*.c)) runtime/frontend_$(FRONTEND).c
ifeq ($(OS),Windows_NT)
SYS_LIBS = -lshell32
else
SYS_LIBS = -lpthread
endif

GENOBJ = $(patsubst $(GEN)/%.c,$(OBJ)/gen/%.o,$(wildcard $(GEN)/*.c))
GEN7OBJ = $(patsubst $(GEN7)/%.c,$(OBJ)/gen7/%.o,$(wildcard $(GEN7)/*.c))
RTOBJ = $(patsubst runtime/%.c,$(OBJ)/rt/%.o,$(RT))

$(OUT): $(GENOBJ) $(GEN7OBJ) $(RTOBJ)
	$(CC) -o $@ $^ $(RES) $(SDL_LIBS) -lm $(SYS_LIBS) $(LDFLAGS)

$(OBJ)/gen/%.o: $(GEN)/%.c runtime/cpu.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(PORTABLE) $(DEFS) -Iruntime -I$(GEN) -c $< -o $@

$(OBJ)/gen7/%.o: $(GEN7)/%.c runtime/cpu.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(PORTABLE) $(DEFS) -Iruntime -I$(GEN7) -c $< -o $@

$(OBJ)/rt/%.o: runtime/%.c runtime/nds.h runtime/cpu.h runtime/coro.h runtime/frontend.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -Wall -Wextra -Wno-unused-parameter $(PORTABLE) -ftrivial-auto-var-init=zero $(DEFS) $(SDL_CFLAGS) -Iruntime -I$(GEN) -c $< -o $@

clean:
	rm -rf $(OBJ) $(OUT)
.PHONY: clean
