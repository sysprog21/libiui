/*
 * examples/calculator.c - button-grid calculator
 */

#include "demo.h"

#define CALC_MARGIN 6
#define CALC_BTN_W 46
#define CALC_BTN_H 40
#define CALC_BTN_PAD 6
#define CALC_COLS 4
#define CALC_GRID_W \
    ((CALC_BTN_W * CALC_COLS) + (CALC_BTN_PAD * (CALC_COLS - 1)))
#define CALC_WIN_W (CALC_GRID_W + CALC_MARGIN * 2 + 20)

/* Calculator state */
typedef struct {
    char display[64];
    size_t cursor;
    double accumulator, operand; /* calculation values */
    char operation;
    bool new_input;
    bool neg_pending; /* +/- pressed before the digits of the next operand */
} calculator_state_t;

static calculator_state_t calc_state;

static void calc_init(calculator_state_t *calc)
{
    memset(calc, 0, sizeof(*calc));
    calc->display[0] = '0';
    calc->display[1] = '\0';
    calc->cursor = 1;
    calc->new_input = true;
}

static void calc_input_digit(calculator_state_t *calc, char digit)
{
    bool zero = !strcmp(calc->display, "0") || !strcmp(calc->display, "-0");
    if (calc->new_input || zero) {
        /* A sign the user pressed for this operand stays; the sign of a result
         * does not carry over to the next operand
         */
        bool neg =
            calc->display[0] == '-' && (calc->neg_pending || !calc->new_input);
        calc->display[0] = neg ? '-' : digit;
        calc->display[1] = neg ? digit : '\0';
        calc->display[2] = '\0';
        calc->cursor = neg ? 2 : 1;
        calc->new_input = false;
        calc->neg_pending = false;
        return;
    }
    size_t len = strlen(calc->display);
    if (len < sizeof(calc->display) - 1) {
        calc->display[len] = digit;
        calc->display[len + 1] = '\0';
        calc->cursor = len + 1;
    }
}

static void calc_input_decimal(calculator_state_t *calc)
{
    if (!strchr(calc->display, '.')) {
        size_t len = strlen(calc->display);
        if (len < sizeof(calc->display) - 1) {
            calc->display[len] = '.';
            calc->display[len + 1] = '\0';
            calc->cursor = len + 1;
            calc->new_input = false;
        }
    }
}

static void calc_negate(calculator_state_t *calc)
{
    if (calc->display[0] == '-') {
        memmove(calc->display, calc->display + 1, strlen(calc->display));
    } else {
        size_t len = strlen(calc->display);
        if (len + 1 < sizeof(calc->display)) {
            memmove(calc->display + 1, calc->display, len + 1);
            calc->display[0] = '-';
        }
    }
    if (calc->new_input)
        calc->neg_pending = calc->display[0] == '-';
    calc->cursor = strlen(calc->display);
}

static void calc_clear(calculator_state_t *calc)
{
    calc->display[0] = '0';
    calc->display[1] = '\0';
    calc->cursor = 1;
    calc->new_input = true;
    calc->neg_pending = false;
}

static void calc_clear_all(calculator_state_t *calc)
{
    calc_init(calc);
}

/* The pending operation applied to the accumulator and the operand */
static double calc_apply(const calculator_state_t *calc, double operand)
{
    double result = calc->accumulator;
    switch (calc->operation) {
    case '+':
        result += operand;
        break;
    case '-':
        result -= operand;
        break;
    case '*':
        result *= operand;
        break;
    case '/':
        result = (operand != 0.0) ? result / operand : 0.0;
        break;
    default:
        result = operand;
        break;
    }
    return result;
}

static void calc_show(calculator_state_t *calc, double value)
{
    snprintf(calc->display, sizeof(calc->display), "%.10g", value);
    calc->cursor = strlen(calc->display);
    calc->new_input = true;
    calc->neg_pending = false;
}

static void calc_operation(calculator_state_t *calc, char op)
{
    /* An operator pressed after an operand completes the pending operation, so
     * 2 + 3 + 4 shows 5 before the second plus and ends at 9
     */
    double value = atof(calc->display);
    if (calc->operation && !calc->new_input) {
        value = calc_apply(calc, value);
        calc_show(calc, value); /* the next step uses value, not its rounding */
    }
    calc->accumulator = value;
    calc->operation = op;
    calc->new_input = true;
    calc->neg_pending = false;
}

static void calc_equals(calculator_state_t *calc)
{
    calc->operand = atof(calc->display);
    calc_show(calc, calc_apply(calc, calc->operand));
    calc->operation = 0; /* the next operator starts from this result */
}

static void calculator_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    calculator_state_t *calc = &calc_state;
    demo_window_begin(env, &demo_calculator);

    iui_text(ui, IUI_ALIGN_RIGHT, "%s", calc->display);
    iui_newline(ui);
    iui_divider(ui);

    iui_layout_begin(ui, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID,
                                               .cols = CALC_COLS,
                                               .cell_w = CALC_BTN_W,
                                               .cell_h = CALC_BTN_H,
                                               .pad = CALC_BTN_PAD});

    if (iui_button(ui, &(iui_button_options) {.label = "C",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_clear(calc);
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "+/-",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_negate(calc);
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "AC",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_clear_all(calc);
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "/",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_operation(calc, '/');
    iui_layout_next(ui, NULL);

    if (iui_button(ui, &(iui_button_options) {.label = "7",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '7');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "8",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '8');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "9",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '9');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "*",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_operation(calc, '*');
    iui_layout_next(ui, NULL);

    if (iui_button(ui, &(iui_button_options) {.label = "4",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '4');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "5",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '5');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "6",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '6');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "-",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_operation(calc, '-');
    iui_layout_next(ui, NULL);

    if (iui_button(ui, &(iui_button_options) {.label = "1",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '1');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "2",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '2');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "3",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '3');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "+",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_operation(calc, '+');
    iui_layout_next(ui, NULL);

    if (iui_button(ui, &(iui_button_options) {.label = "0",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_digit(calc, '0');
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "00",
                                              .alignment = IUI_ALIGN_CENTER})) {
        calc_input_digit(calc, '0');
        calc_input_digit(calc, '0');
    }
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = ".",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_input_decimal(calc);
    iui_layout_next(ui, NULL);
    if (iui_button(ui, &(iui_button_options) {.label = "=",
                                              .alignment = IUI_ALIGN_CENTER}))
        calc_equals(calc);

    iui_layout_end(ui);
    demo_window_end(env);
}

static void calculator_init(void)
{
    calc_init(&calc_state);
}

const demo_t demo_calculator = {
    .id = "calculator",
    .title = "Calculator",
    .width = CALC_WIN_W,
    .window_flags = 0,
    .init = calculator_init,
    .draw = calculator_draw,
};
