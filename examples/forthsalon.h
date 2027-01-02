/*
 * A Forth dialect compatible with Forth Salon (forthsalon.appspot.com) used as
 * a pixel shader.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "demo.h"

/* Canvas resolution — 256x256 gives near-display-native detail at ~400px output
 * and avoids visible pixel grid artifacts.
 */
#define FS_CANVAS_W 256
#define FS_CANVAS_H 256

/* Interpreter limits */
#define FS_MAX_CODE 2048
#define FS_MAX_WORDS 64
#define FS_MAX_WORD_NAME 32
#define FS_D_STACK_SIZE 64
#define FS_R_STACK_SIZE 32
#define FS_MEMORY_SLOTS 16

/* Bytecode instruction: either an opcode or a double immediate */
typedef union {
    int op;
    double num;
    int target;
} fs_inst_t;

/* Compiled Forth program */
typedef struct {
    fs_inst_t code[FS_MAX_CODE];
    int code_len;
    int canvas_w, canvas_h;
} fs_program_t;

/* Per-window state — embed in demo_state_t */
typedef struct {
    fs_program_t program;
    uint32_t canvas[FS_CANVAS_H][FS_CANVAS_W]; /* ARGB pixel buffer */
    double time;
    int tab; /* active example index */
    bool compiled;
} forthsalon_state_t;

/* Bytecode opcodes */

enum {
    FS_OP_HALT = 0,
    FS_OP_NUMBER,  /* followed by double */
    FS_OP_JUMP_IF, /* followed by absolute target */
    FS_OP_JUMP,    /* followed by absolute target */
    FS_OP_NOP,     /* then-marker (no-op) */

    /* Variables */
    FS_OP_X,
    FS_OP_Y,
    FS_OP_T,
    FS_OP_DT,
    FS_OP_MX,
    FS_OP_MY,

    /* Stack manipulation */
    FS_OP_DUP,
    FS_OP_2DUP,
    FS_OP_DROP,
    FS_OP_SWAP,
    FS_OP_OVER,
    FS_OP_ROT,
    FS_OP_NROT, /* -rot */

    /* Return stack */
    FS_OP_TO_R,   /* >r / push */
    FS_OP_FROM_R, /* r> / pop */
    FS_OP_R_AT,   /* r@ */

    /* Arithmetic */
    FS_OP_ADD,
    FS_OP_SUB,
    FS_OP_MUL,
    FS_OP_DIV,
    FS_OP_MOD,
    FS_OP_POW,
    FS_OP_NEGATE,

    /* Math functions */
    FS_OP_SIN,
    FS_OP_COS,
    FS_OP_TAN,
    FS_OP_ATAN2,
    FS_OP_LOG,
    FS_OP_EXP,
    FS_OP_SQRT,
    FS_OP_FLOOR,
    FS_OP_CEIL,
    FS_OP_ABS,
    FS_OP_MIN,
    FS_OP_MAX,
    FS_OP_PI,
    FS_OP_RANDOM,

    /* Comparison */
    FS_OP_EQ,
    FS_OP_NE,
    FS_OP_LT,
    FS_OP_GT,
    FS_OP_LE,
    FS_OP_GE,

    /* Logic */
    FS_OP_AND,
    FS_OP_OR,
    FS_OP_NOT,

    /* Memory */
    FS_OP_FETCH, /* @ */
    FS_OP_STORE, /* ! */

    /* Complex arithmetic */
    FS_OP_ZADD, /* z+ */
    FS_OP_ZMUL, /* z* */

    /* sf-specific: pop one value, set canvas dimension */
    FS_OP_WIDTH,
    FS_OP_HEIGHT,

    /* Stubs */
    FS_OP_SAMPLE,
    FS_OP_BWSAMPLE,
    FS_OP_AUDIO,
    FS_OP_BUTTON,
    FS_OP_BUTTONS,
};


/* Variables visible to a running program */
typedef struct {
    double x, y, t, dt;
    double memory[FS_MEMORY_SLOTS];
} fs_vars_t;

/* Compile Forth source to bytecode; false on error (forthsalon-compile.c) */
bool fs_compile(fs_program_t *prog, const char *source);

/* Run a program once; leaves R, G, B on d_stack (forthsalon-vm.c) */
void fs_run(const fs_program_t *prog,
            fs_vars_t *vars,
            double *d_stack,
            int *d_top);
