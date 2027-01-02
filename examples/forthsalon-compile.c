/*
 * examples/forthsalon-compile.c - Forth Salon source to bytecode compiler
 */

#include "forthsalon.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Builtin word table */

typedef struct {
    const char *name;
    int opcode;
} fs_builtin_t;

static const fs_builtin_t fs_builtins[] = {
    {"x", FS_OP_X},
    {"y", FS_OP_Y},
    {"t", FS_OP_T},
    {"dt", FS_OP_DT},
    {"mx", FS_OP_MX},
    {"my", FS_OP_MY},
    {"dup", FS_OP_DUP},
    {"2dup", FS_OP_2DUP},
    {"drop", FS_OP_DROP},
    {"swap", FS_OP_SWAP},
    {"over", FS_OP_OVER},
    {"rot", FS_OP_ROT},
    {"-rot", FS_OP_NROT},
    {">r", FS_OP_TO_R},
    {"r>", FS_OP_FROM_R},
    {"r@", FS_OP_R_AT},
    {"push", FS_OP_TO_R},
    {"pop", FS_OP_FROM_R},
    {"+", FS_OP_ADD},
    {"-", FS_OP_SUB},
    {"*", FS_OP_MUL},
    {"/", FS_OP_DIV},
    {"mod", FS_OP_MOD},
    {"pow", FS_OP_POW},
    {"**", FS_OP_POW},
    {"negate", FS_OP_NEGATE},
    {"sin", FS_OP_SIN},
    {"cos", FS_OP_COS},
    {"tan", FS_OP_TAN},
    {"atan2", FS_OP_ATAN2},
    {"log", FS_OP_LOG},
    {"exp", FS_OP_EXP},
    {"sqrt", FS_OP_SQRT},
    {"floor", FS_OP_FLOOR},
    {"ceil", FS_OP_CEIL},
    {"abs", FS_OP_ABS},
    {"min", FS_OP_MIN},
    {"max", FS_OP_MAX},
    {"pi", FS_OP_PI},
    {"random", FS_OP_RANDOM},
    {"=", FS_OP_EQ},
    {"<>", FS_OP_NE},
    {"<", FS_OP_LT},
    {">", FS_OP_GT},
    {"<=", FS_OP_LE},
    {">=", FS_OP_GE},
    {"and", FS_OP_AND},
    {"or", FS_OP_OR},
    {"not", FS_OP_NOT},
    {"@", FS_OP_FETCH},
    {"!", FS_OP_STORE},
    {"z+", FS_OP_ZADD},
    {"z*", FS_OP_ZMUL},
    {"width", FS_OP_WIDTH},
    {"height", FS_OP_HEIGHT},
    {"sample", FS_OP_SAMPLE},
    {"bwsample", FS_OP_BWSAMPLE},
    {"audio", FS_OP_AUDIO},
    {"button", FS_OP_BUTTON},
    {"buttons", FS_OP_BUTTONS},
    {NULL, 0},
};

/* Parse Forth source into bytecode */

/* A user-defined word stores its compiled body in a temp buffer */
typedef struct {
    char name[FS_MAX_WORD_NAME];
    fs_inst_t body[FS_MAX_CODE / 4];
    int body_len;
} fs_word_t;

typedef struct {
    fs_program_t *prog;
    fs_word_t words[FS_MAX_WORDS];
    int n_words;

    /* Current compilation target: either main code or a word body */
    fs_inst_t *code;
    int *code_len;
    int code_cap;

    /* Jump stack for if/else/then */
    int jump_stack[32];
    int jump_top;

    int defining_word; /* -1 = compiling to main, >=0 = compiling word index */
} fs_compiler_t;

static void fs_compiler_init(fs_compiler_t *c, fs_program_t *prog)
{
    memset(c, 0, sizeof(*c));
    c->prog = prog;
    prog->code_len = 0;
    prog->canvas_w = FS_CANVAS_W;
    prog->canvas_h = FS_CANVAS_H;
    c->code = prog->code;
    c->code_len = &prog->code_len;
    c->code_cap = FS_MAX_CODE;
    c->defining_word = -1;
    c->jump_top = 0;
    c->n_words = 0;
}

static bool fs_emit(fs_compiler_t *c, fs_inst_t inst)
{
    if (*c->code_len >= c->code_cap)
        return false;
    c->code[(*c->code_len)++] = inst;
    return true;
}

static bool fs_emit_op(fs_compiler_t *c, int op)
{
    return fs_emit(c, (fs_inst_t) {.op = op});
}

static bool fs_emit_number(fs_compiler_t *c, double num)
{
    if (!fs_emit_op(c, FS_OP_NUMBER))
        return false;
    return fs_emit(c, (fs_inst_t) {.num = num});
}

static int fs_find_builtin(const char *name)
{
    for (int i = 0; fs_builtins[i].name; i++) {
        if (!strcmp(fs_builtins[i].name, name))
            return fs_builtins[i].opcode;
    }
    return -1;
}

static int fs_find_word(const fs_compiler_t *c, const char *name)
{
    for (int i = 0; i < c->n_words; i++) {
        if (!strcmp(c->words[i].name, name))
            return i;
    }
    return -1;
}

/* Inline a user-defined word's body into the current code stream */
static bool fs_inline_word(fs_compiler_t *c, int word_idx)
{
    const fs_word_t *w = &c->words[word_idx];
    int start_offset = *c->code_len;
    for (int i = 0; i < w->body_len; i++) {
        if (w->body[i].op == FS_OP_JUMP_IF || w->body[i].op == FS_OP_JUMP) {
            int op = w->body[i].op;
            if (!fs_emit_op(c, op))
                return false;
            i++;
            /* Adjust jump target relative to inlined position */
            int orig_target = w->body[i].target;
            if (!fs_emit(c, (fs_inst_t) {.target = start_offset + orig_target}))
                return false;
        } else if (w->body[i].op == FS_OP_NUMBER) {
            if (!fs_emit_op(c, FS_OP_NUMBER))
                return false;
            i++;
            if (!fs_emit(c, (fs_inst_t) {.num = w->body[i].num}))
                return false;
        } else {
            if (!fs_emit(c, w->body[i]))
                return false;
        }
    }
    return true;
}

static bool fs_parse_number(const char *word, double *out)
{
    char *end;
    *out = strtod(word, &end);
    return *end == '\0' && end != word;
}

/* Handle a single token during compilation */
static bool fs_handle_token(fs_compiler_t *c, const char *token)
{
    /* Word definition start */
    if (!strcmp(token, ":")) {
        if (c->defining_word >= 0)
            return false; /* nested definitions not allowed */
        /* The next token will be the word name — signal by setting
         * defining_word to a sentinel
         */
        c->defining_word = -2; /* waiting for name */
        return true;
    }

    /* If we're waiting for a word name after ':' */
    if (c->defining_word == -2) {
        if (c->n_words >= FS_MAX_WORDS)
            return false;
        int idx = c->n_words++;
        size_t len = strlen(token);
        if (len >= FS_MAX_WORD_NAME)
            return false;
        memcpy(c->words[idx].name, token, len + 1);
        c->words[idx].body_len = 0;
        c->defining_word = idx;
        /* Redirect compilation to word body */
        c->code = c->words[idx].body;
        c->code_len = &c->words[idx].body_len;
        c->code_cap = (int) (sizeof(c->words[idx].body) / sizeof(fs_inst_t));
        c->jump_top = 0;
        return true;
    }

    /* Word definition end */
    if (!strcmp(token, ";")) {
        if (c->defining_word < 0)
            return false;
        /* Switch back to main code */
        c->defining_word = -1;
        c->code = c->prog->code;
        c->code_len = &c->prog->code_len;
        c->code_cap = FS_MAX_CODE;
        c->jump_top = 0;
        return true;
    }

    /* Comment: backslash to end of line — handled in tokenizer
     *
     * Comment: ( ... ) — handled in tokenizer
     */

    /* Control flow: if */
    if (!strcmp(token, "if")) {
        if (c->jump_top >= 32)
            return false;
        if (!fs_emit_op(c, FS_OP_JUMP_IF))
            return false;
        c->jump_stack[c->jump_top++] = *c->code_len;
        return fs_emit(c, (fs_inst_t) {.target = 0}); /* placeholder */
    }

    /* Control flow: else */
    if (!strcmp(token, "else")) {
        if (c->jump_top < 1)
            return false;
        int if_target_slot = c->jump_stack[--c->jump_top];
        if (!fs_emit_op(c, FS_OP_JUMP))
            return false;
        c->jump_stack[c->jump_top++] = *c->code_len;
        if (!fs_emit(c, (fs_inst_t) {.target = 0}))
            return false;
        /* Patch the if-branch to jump here */
        c->code[if_target_slot].target = *c->code_len;
        return true;
    }

    /* Control flow: then */
    if (!strcmp(token, "then")) {
        if (c->jump_top < 1)
            return false;
        int target_slot = c->jump_stack[--c->jump_top];
        c->code[target_slot].target = *c->code_len;
        return true;
    }

    /* Try as number */
    double num;
    if (fs_parse_number(token, &num))
        return fs_emit_number(c, num);

    /* Try as builtin */
    int op = fs_find_builtin(token);
    if (op >= 0)
        return fs_emit_op(c, op);

    /* Try as user-defined word (inline it) */
    int wi = fs_find_word(c, token);
    if (wi >= 0)
        return fs_inline_word(c, wi);

    return false; /* unknown word */
}

bool fs_compile(fs_program_t *prog, const char *source)
{
    fs_compiler_t compiler;
    fs_compiler_init(&compiler, prog);

    const char *p = source;
    char token[FS_MAX_WORD_NAME];

    while (*p) {
        /* Skip whitespace */
        while (*p && isspace((unsigned char) *p))
            p++;
        if (!*p)
            break;

        /* Handle line comments: \ to end of line */
        if (*p == '\\') {
            while (*p && *p != '\n')
                p++;
            continue;
        }

        /* Handle parenthesized comments: ( ... ) */
        if (*p == '(') {
            while (*p && *p != ')')
                p++;
            if (*p == ')')
                p++;
            continue;
        }

        /* Extract token */
        int len = 0;
        while (*p && !isspace((unsigned char) *p) &&
               len < FS_MAX_WORD_NAME - 1) {
            token[len++] = *p++;
        }
        token[len] = '\0';

        if (!fs_handle_token(&compiler, token))
            return false;
    }

    /* Emit halt */
    if (!fs_emit_op(&compiler, FS_OP_HALT))
        return false;

    return true;
}
