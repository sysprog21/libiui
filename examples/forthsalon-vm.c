/*
 * examples/forthsalon-vm.c - Forth Salon bytecode interpreter
 */

#include "forthsalon.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Memory slot of a stack value: truncated toward zero and wrapped into range.
 * The value is reduced while still a double, as converting one outside the int
 * range is undefined; a non-finite value selects slot 0.
 */
static int fs_slot(double v)
{
    if (!isfinite(v))
        return 0;
    int slot = (int) fmod(v, FS_MEMORY_SLOTS);
    return slot < 0 ? slot + FS_MEMORY_SLOTS : slot;
}

/* VM execution */

void fs_run(const fs_program_t *prog,
            fs_vars_t *vars,
            double *d_stack,
            int *d_top)
{
    double r_stack[FS_R_STACK_SIZE];
    int r_top = 0;
    int pc = 0;
    int ds = 0;

#define DPUSH(v)                  \
    do {                          \
        if (ds < FS_D_STACK_SIZE) \
            d_stack[ds++] = (v);  \
    } while (0)
#define DPOP() (ds > 0 ? d_stack[--ds] : 0.0)
#define RPUSH(v)                     \
    do {                             \
        if (r_top < FS_R_STACK_SIZE) \
            r_stack[r_top++] = (v);  \
    } while (0)
#define RPOP() (r_top > 0 ? r_stack[--r_top] : 0.0)

    while (pc < prog->code_len) {
        int op = prog->code[pc].op;
        pc++;

        switch (op) {
        case FS_OP_HALT:
            goto done;

        case FS_OP_NUMBER:
            DPUSH(prog->code[pc].num);
            pc++;
            break;

        case FS_OP_JUMP_IF: {
            int target = prog->code[pc].target;
            pc++;
            if (DPOP() == 0.0)
                pc = target;
            break;
        }

        case FS_OP_JUMP:
            pc = prog->code[pc].target;
            break;

        case FS_OP_NOP:
            break;

        case FS_OP_X:
            DPUSH(vars->x);
            break;
        case FS_OP_Y:
            DPUSH(vars->y);
            break;
        case FS_OP_T:
            DPUSH(vars->t);
            break;
        case FS_OP_DT:
            DPUSH(vars->dt);
            break;
        case FS_OP_MX:
            DPUSH(0.0);
            break;
        case FS_OP_MY:
            DPUSH(0.0);
            break;

        case FS_OP_DUP: {
            double v = ds > 0 ? d_stack[ds - 1] : 0.0;
            DPUSH(v);
            break;
        }
        case FS_OP_2DUP: {
            double b = ds > 0 ? d_stack[ds - 1] : 0.0;
            double a = ds > 1 ? d_stack[ds - 2] : 0.0;
            DPUSH(a);
            DPUSH(b);
            break;
        }
        case FS_OP_DROP:
            if (ds > 0)
                ds--;
            break;
        case FS_OP_SWAP: {
            if (ds >= 2) {
                double a = d_stack[ds - 2];
                d_stack[ds - 2] = d_stack[ds - 1];
                d_stack[ds - 1] = a;
            }
            break;
        }
        case FS_OP_OVER: {
            double v = ds >= 2 ? d_stack[ds - 2] : 0.0;
            DPUSH(v);
            break;
        }
        case FS_OP_ROT: {
            double c = DPOP();
            double b = DPOP();
            double a = DPOP();
            DPUSH(b);
            DPUSH(c);
            DPUSH(a);
            break;
        }
        case FS_OP_NROT: {
            double c = DPOP();
            double b = DPOP();
            double a = DPOP();
            DPUSH(c);
            DPUSH(a);
            DPUSH(b);
            break;
        }

        case FS_OP_TO_R:
            RPUSH(DPOP());
            break;
        case FS_OP_FROM_R:
            DPUSH(RPOP());
            break;
        case FS_OP_R_AT:
            DPUSH(r_top > 0 ? r_stack[r_top - 1] : 0.0);
            break;

        case FS_OP_ADD: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a + b);
            break;
        }
        case FS_OP_SUB: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a - b);
            break;
        }
        case FS_OP_MUL: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a * b);
            break;
        }
        case FS_OP_DIV: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(b == 0.0 ? INFINITY : a / b);
            break;
        }
        case FS_OP_MOD: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(fmod(a, b));
            break;
        }
        case FS_OP_POW: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(pow(fabs(a), b));
            break;
        }
        case FS_OP_NEGATE:
            if (ds > 0)
                d_stack[ds - 1] = -d_stack[ds - 1];
            break;

        case FS_OP_SIN:
            if (ds > 0)
                d_stack[ds - 1] = sin(d_stack[ds - 1]);
            break;
        case FS_OP_COS:
            if (ds > 0)
                d_stack[ds - 1] = cos(d_stack[ds - 1]);
            break;
        case FS_OP_TAN:
            if (ds > 0)
                d_stack[ds - 1] = tan(d_stack[ds - 1]);
            break;
        case FS_OP_ATAN2: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(atan2(a, b));
            break;
        }
        case FS_OP_LOG:
            if (ds > 0)
                d_stack[ds - 1] = log(fabs(d_stack[ds - 1]));
            break;
        case FS_OP_EXP:
            if (ds > 0)
                d_stack[ds - 1] = exp(d_stack[ds - 1]);
            break;
        case FS_OP_SQRT:
            if (ds > 0)
                d_stack[ds - 1] = sqrt(fabs(d_stack[ds - 1]));
            break;
        case FS_OP_FLOOR:
            if (ds > 0)
                d_stack[ds - 1] = floor(d_stack[ds - 1]);
            break;
        case FS_OP_CEIL:
            if (ds > 0)
                d_stack[ds - 1] = ceil(d_stack[ds - 1]);
            break;
        case FS_OP_ABS:
            if (ds > 0)
                d_stack[ds - 1] = fabs(d_stack[ds - 1]);
            break;
        case FS_OP_MIN: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(fmin(a, b));
            break;
        }
        case FS_OP_MAX: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(fmax(a, b));
            break;
        }
        case FS_OP_PI:
            DPUSH(M_PI);
            break;
        case FS_OP_RANDOM:
            DPUSH((double) rand() / (double) RAND_MAX);
            break;

        case FS_OP_EQ: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a == b ? 1.0 : 0.0);
            break;
        }
        case FS_OP_NE: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a != b ? 1.0 : 0.0);
            break;
        }
        case FS_OP_LT: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a < b ? 1.0 : 0.0);
            break;
        }
        case FS_OP_GT: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a > b ? 1.0 : 0.0);
            break;
        }
        case FS_OP_LE: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a <= b ? 1.0 : 0.0);
            break;
        }
        case FS_OP_GE: {
            double b = DPOP();
            double a = DPOP();
            DPUSH(a >= b ? 1.0 : 0.0);
            break;
        }

        case FS_OP_AND: {
            double b = DPOP();
            double a = DPOP();
            DPUSH((a != 0.0 && b != 0.0) ? 1.0 : 0.0);
            break;
        }
        case FS_OP_OR: {
            double b = DPOP();
            double a = DPOP();
            DPUSH((a != 0.0 || b != 0.0) ? 1.0 : 0.0);
            break;
        }
        case FS_OP_NOT:
            if (ds > 0)
                d_stack[ds - 1] = (d_stack[ds - 1] != 0.0) ? 0.0 : 1.0;
            break;

        case FS_OP_FETCH: {
            double sval = DPOP();
            int slot = fs_slot(sval);
            DPUSH(vars->memory[slot]);
            break;
        }
        case FS_OP_STORE: {
            double v = DPOP();
            double sval = DPOP();
            int slot = fs_slot(sval);
            vars->memory[slot] = v;
            break;
        }

        case FS_OP_ZADD: {
            double bi = DPOP();
            double br = DPOP();
            double ai = DPOP();
            double ar = DPOP();
            DPUSH(ar + br);
            DPUSH(ai + bi);
            break;
        }
        case FS_OP_ZMUL: {
            double bi = DPOP();
            double br = DPOP();
            double ai = DPOP();
            double ar = DPOP();
            DPUSH(ar * br - ai * bi);
            DPUSH(ar * bi + ai * br);
            break;
        }

        case FS_OP_WIDTH:
            /* pop canvas width (ignored — we use fixed size) */
            if (ds > 0)
                ds--;
            break;
        case FS_OP_HEIGHT:
            if (ds > 0)
                ds--;
            break;

        case FS_OP_SAMPLE:
            /* stub: pop x,y, push r,g,b=0 */
            if (ds >= 2)
                ds -= 2;
            else
                ds = 0;
            DPUSH(0);
            DPUSH(0);
            DPUSH(0);
            break;
        case FS_OP_BWSAMPLE:
            if (ds >= 2)
                ds -= 2;
            else
                ds = 0;
            DPUSH(0);
            break;
        case FS_OP_AUDIO:
            if (ds > 0)
                ds--;
            break;
        case FS_OP_BUTTON:
            if (ds > 0)
                d_stack[ds - 1] = 0.0;
            break;
        case FS_OP_BUTTONS:
            DPUSH(0.0);
            break;
        }
    }

done:
    *d_top = ds;

#undef DPUSH
#undef DPOP
#undef RPUSH
#undef RPOP
}
