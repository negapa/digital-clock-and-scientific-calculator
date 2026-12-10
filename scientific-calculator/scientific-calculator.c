/*
 * Scientific calculator for the ATmega16 with an LM016L LCD and the 4x6 keypad.
 * It continues the first calculator of the lab.
 *
 * The % key is SHIFT. SHIFT and then another key gives a second function:
 *   7 sin   8 cos   9 tan        4 log   5 ln   6 x^2
 *   1 1/x   2 n!    3 pi         0 e     . +/-
 * The angles are in degrees.
 */
#include <alcd.h>
#include <mega16.h>
#include <io.h>
#include <stdlib.h>
#include <delay.h>
#include <ctype.h>
#include <string.h>
#include <math.h>

#define PI_VALUE 3.14159265
#define E_VALUE 2.71828183
#define EXPR_SIZE 41
#define ENTRY_SIZE 16
#define MAX_DIGITS 9
#define LARGEST 1000000000.0

char expr[EXPR_SIZE];
unsigned char expr_len;
char entry[ENTRY_SIZE];
unsigned char entry_len;
float accumulator;
float memory;
float shown;
char operation;
unsigned char showing_result;
unsigned char error;
unsigned char shift;
char last_key;

/* ---- numbers to text and back ---- */

void format_number(float value, char *out)
{
    float a = fabs(value);
    float scaled, limit;
    char digits[12];
    unsigned long n;
    unsigned char count, decimals, int_digits, skip, i;

    if (value < 0) {
        *out++ = '-';
    }
    if (a == 0) {
        *out++ = '0';
        *out = 0;
        return;
    }

    int_digits = 1;
    limit = 10;
    while (a >= limit) {
        int_digits++;
        limit = limit * 10;
    }
    decimals = 0;
    if (int_digits < 7) {
        decimals = 7 - int_digits;
    }
    scaled = a;
    for (i = 0; i < decimals; i++) {
        scaled = scaled * 10;
    }
    n = (unsigned long)(scaled + 0.5);
    count = 0;
    do {
        digits[count++] = '0' + n % 10;
        n = n / 10;
    } while (n > 0 || count <= decimals);
    for (i = count; i > decimals; i--) {
        *out++ = digits[i - 1];
    }
    skip = 0;
    while (skip < decimals && digits[skip] == '0') {
        skip++;
    }
    if (skip < decimals) {
        *out++ = '.';
        for (i = decimals; i > skip; i--) {
            *out++ = digits[i - 1];
        }
    }
    *out = 0;
}

/* the typed number as a float */
float parse_entry(void)
{
    float integer = 0;
    float fraction = 0;
    float scale = 1;
    float result;
    unsigned char after_point = 0;
    unsigned char negative = 0;
    unsigned char i = 0;

    if (entry[0] == '-') {
        negative = 1;
        i = 1;
    }
    while (i < entry_len) {
        if (entry[i] == '.') {
            after_point = 1;
        } else if (!after_point) {
            integer = integer * 10 + (entry[i] - '0');
        } else {
            scale = scale / 10;
            fraction = fraction + (entry[i] - '0') * scale;
        }
        i++;
    }
    result = integer + fraction;
    if (negative) {
        return -result;
    }
    return result;
}

/* ---- the arithmetic ---- */

float sum(float x, float y) {
    return x + y;
}

float sub(float x, float y) {
    return x - y;
}

float mul(float x, float y) {
    return x * y;
}

float div(float x, float y) {
    if (y == 0) {
        error = 1;
        return 0;
    }
    return x / y;
}

float power(float base, float exponent) {
    float result = 1;
    int times, i;

    if (exponent == floor(exponent) && fabs(exponent) <= 99) {
        times = (int)fabs(exponent);
        for (i = 0; i < times; i++) {
            result = result * base;
        }
        if (exponent < 0) {
            if (result == 0) {
                error = 1;
                return 0;
            }
            result = 1 / result;
        }
        return result;
    }
    if (base > 0) {
        return pow(base, exponent);
    }
    error = 1;
    return 0;
}

float radical(float x) {
    if (x < 0) {
        error = 1;
        return 0;
    }
    return sqrt(x);
}

float factorial(float x) {
    float result = 1;
    int n, i;

    if (x < 0 || x != floor(x) || x > 33) {
        error = 1;
        return 0;
    }
    n = (int)x;
    for (i = 2; i <= n; i++) {
        result = result * i;
    }
    return result;
}

/* the angle in degrees to radians */
float to_radians(float angle) {
    return fmod(angle, 360) * PI_VALUE / 180;
}

float sine(float angle) {
    float result = sin(to_radians(angle));

    if (fabs(result) < 0.000001) {
        result = 0;
    }
    return result;
}

float cosine(float angle) {
    float result = cos(to_radians(angle));

    if (fabs(result) < 0.000001) {
        result = 0;
    }
    return result;
}

float tangent(float angle) {
    float c = cosine(angle);

    if (c == 0) {
        error = 1;
        return 0;
    }
    return sine(angle) / c;
}

// the result has to be a number that fits on the screen
unsigned char too_big(float x) {
    return x != x || fabs(x) > LARGEST;
}

float calculate(float x, char op, float y) {
    float r = 0;

    switch (op) {
        case '+': r = sum(x, y); break;
        case '-': r = sub(x, y); break;
        case 'x': r = mul(x, y); break;
        case '/': r = div(x, y); break;
        case '^': r = power(x, y); break;
    }
    if (too_big(r)) {
        error = 1;
    }
    if (error) {
        return 0;
    }
    return r;
}

/* ---- the number being typed ---- */

unsigned char entry_has_digit(void) {
    unsigned char i;

    for (i = 0; i < entry_len; i++) {
        if (entry[i] >= '0' && entry[i] <= '9') {
            return 1;
        }
    }
    return 0;
}

void clear_entry(void) {
    entry[0] = 0;
    entry_len = 0;
}

void clear_all(void) {
    expr[0] = 0;
    expr_len = 0;
    clear_entry();
    accumulator = 0;
    operation = 0;
    shown = 0;
    showing_result = 0;
    error = 0;
    shift = 0;
}

void append_expr(char ch) {
    if (expr_len < EXPR_SIZE - 1) {
        expr[expr_len++] = ch;
        expr[expr_len] = 0;
    }
}

void append_expr_text(char *text) {
    while (*text) {
        append_expr(*text++);
    }
}

void append_entry(char ch) {
    entry[entry_len++] = ch;
    entry[entry_len] = 0;
    append_expr(ch);
}

/* the typed number is replaced by text, in the entry and in the expression */
void replace_entry(char *text) {
    expr_len = expr_len - entry_len;
    expr[expr_len] = 0;
    clear_entry();
    while (*text) {
        append_entry(*text++);
    }
}

void show_result(float result) {
    accumulator = result;
    shown = result;
    operation = 0;
    clear_entry();
    showing_result = 1;
}

void show_error(void) {
    clear_entry();
    accumulator = 0;
    shown = 0;
    operation = 0;
    showing_result = 1;
    error = 1;
}

/* the number on the display: what is being typed, otherwise the last result */
float display_value(void) {
    if (entry_has_digit()) {
        return parse_entry();
    }
    return shown;
}

/* ---- the keys ---- */

void press_digit(char digit) {
    unsigned char i, digits = 0;

    if (showing_result) {
        clear_all();
    }
    if (expr_len >= EXPR_SIZE - 1) {
        return;
    }
    for (i = 0; i < entry_len; i++) {
        if (entry[i] >= '0' && entry[i] <= '9') {
            digits++;
        }
    }
    if (digits >= MAX_DIGITS) {
        return;
    }
    if (strcmp(entry, "0") == 0 || strcmp(entry, "-0") == 0) {
        if (digit == '0') {
            return;
        }
        entry[entry_len - 1] = digit;
        expr[expr_len - 1] = digit;
        return;
    }
    append_entry(digit);
}

void press_point(void) {
    if (showing_result) {
        clear_all();
    }
    if (expr_len >= EXPR_SIZE - 1 || strchr(entry, '.') != 0) {
        return;
    }
    if (!entry_has_digit()) {
        append_entry('0');
    }
    append_entry('.');
}

void press_operator(char key) {
    char text[ENTRY_SIZE];
    float result;

    if (error) {
        return;
    }
    // a minus sign where a number is expected starts a negative number
    if (key == '-' && entry_len == 0 && !showing_result && (expr_len == 0 || operation != 0)) {
        append_entry('-');
        return;
    }
    if (entry_len > 0 && !entry_has_digit()) {
        return;
    }
    if (entry_has_digit()) {
        if (operation != 0) {
            result = calculate(accumulator, operation, parse_entry());
            if (error) {
                show_error();
                return;
            }
            accumulator = result;
        } else {
            accumulator = parse_entry();
        }
        shown = accumulator;
        clear_entry();
    } else if (showing_result) {
        expr[0] = 0;
        expr_len = 0;
        format_number(shown, text);
        append_expr_text(text);
        accumulator = shown;
        showing_result = 0;
    } else if (operation != 0) {
        expr_len--;
        expr[expr_len] = 0;
    } else {
        append_expr('0');
        accumulator = 0;
    }
    operation = key;
    append_expr(key);
}

void press_equals(void) {
    float result;

    if (error) {
        return;
    }
    if (entry_has_digit()) {
        if (operation != 0) {
            result = calculate(accumulator, operation, parse_entry());
            if (error) {
                show_error();
                return;
            }
        } else {
            result = parse_entry();
        }
    } else if (operation != 0) {
        result = accumulator;
    } else {
        return;
    }
    append_expr('=');
    show_result(result);
}

/* a function of the number on the display: sqrt, sin, cos, tan, log, ln, x^2, 1/x, n! */
void press_function(char name) {
    char text[ENTRY_SIZE];
    char label[5];
    float value, result = 0;

    if (error) {
        return;
    }
    if (entry_has_digit()) {
        value = parse_entry();
        format_number(value, text);
    } else if (showing_result) {
        value = shown;
        format_number(value, text);
    } else {
        return;
    }
    switch (name) {
        case 'r': strcpy(label, "r"); result = radical(value); break;
        case 's': strcpy(label, "sin"); result = sine(value); break;
        case 'c': strcpy(label, "cos"); result = cosine(value); break;
        case 't': strcpy(label, "tan"); result = tangent(value); break;
        case 'l': strcpy(label, "log"); if (value <= 0) { error = 1; } else { result = log10(value); } break;
        case 'n': strcpy(label, "ln"); if (value <= 0) { error = 1; } else { result = log(value); } break;
        case 'q': strcpy(label, "sqr"); result = mul(value, value); break;
        case 'i': strcpy(label, "1/"); result = div(1, value); break;
        case 'f': strcpy(label, "fac"); result = factorial(value); break;
    }
    expr[0] = 0;
    expr_len = 0;
    append_expr_text(label);
    append_expr('(');
    append_expr_text(text);
    append_expr(')');
    if (error || too_big(result)) {
        show_error();
        return;
    }
    show_result(result);
}

void press_constant(float value) {
    char text[ENTRY_SIZE];

    if (showing_result) {
        clear_all();
    }
    format_number(value, text);
    replace_entry(text);
}

void press_sign(void) {
    char text[ENTRY_SIZE];

    if (error) {
        return;
    }
    if (entry_has_digit()) {
        if (entry[0] == '-') {
            strcpy(text, entry + 1);
        } else {
            text[0] = '-';
            strcpy(text + 1, entry);
        }
        replace_entry(text);
    } else if (showing_result) {
        shown = -shown;
        accumulator = shown;
    }
}

void press_memory_recall(void) {
    char text[ENTRY_SIZE];

    if (last_key == 'M') {
        memory = 0;
        return;
    }
    if (showing_result) {
        clear_all();
    }
    format_number(memory, text);
    replace_entry(text);
}

void press_memory_add(char key) {
    float value = display_value();

    if (key == 'p') {
        memory = memory + value;
    } else {
        memory = memory - value;
    }
    if (too_big(memory)) {
        memory = 0;
        show_error();
        return;
    }
    if (operation == 0 && !error) {
        show_result(value);          // the number is used up: the next digit starts a new one
    }
}

/* the key after SHIFT */
void press_shifted(char key) {
    shift = 0;
    if (key == '7') {
        press_function('s');
    } else if (key == '8') {
        press_function('c');
    } else if (key == '9') {
        press_function('t');
    } else if (key == '4') {
        press_function('l');
    } else if (key == '5') {
        press_function('n');
    } else if (key == '6') {
        press_function('q');
    } else if (key == '1') {
        press_function('i');
    } else if (key == '2') {
        press_function('f');
    } else if (key == '3') {
        press_constant(PI_VALUE);
    } else if (key == '0') {
        press_constant(E_VALUE);
    } else if (key == '.') {
        press_sign();
    }
}

void handle_key(char key) {
    if (key == 'O') {
        clear_all();
    } else if (key == '%') {
        shift = !shift;
    } else if (shift) {
        press_shifted(key);
    } else if (isdigit((unsigned char)key)) {
        press_digit(key);
    } else if (key == '.') {
        press_point();
    } else if (key == '+' || key == '-' || key == 'x' || key == '/' || key == '^') {
        press_operator(key);
    } else if (key == 'r') {
        press_function('r');
    } else if (key == '=') {
        press_equals();
    } else if (key == 'M') {
        press_memory_recall();
    } else if (key == 'p' || key == 'm') {
        press_memory_add(key);
    }
    last_key = key;
}

/* ---- the screen ---- */

void show_screen(void) {
    char text[ENTRY_SIZE];
    unsigned char length, i;
    char *start;

    // first row: the expression, its end when it is longer than the screen
    lcd_gotoxy(0, 0);
    start = expr;
    if (expr_len > 16) {
        start = expr + expr_len - 16;
    }
    length = 0;
    while (start[length] && length < 16) {
        lcd_putchar(start[length]);
        length++;
    }
    for (i = length; i < 16; i++) {
        lcd_putchar(' ');
    }

    // second row: the number, on the right
    if (error) {
        strcpy(text, "Error");
    } else if (entry_len > 0) {
        strcpy(text, entry);
    } else {
        format_number(shown, text);
    }
    lcd_gotoxy(0, 1);
    length = strlen(text);
    for (i = length; i < 16; i++) {
        lcd_putchar(' ');
    }
    lcd_puts(text);
}

char key_code(const char *label) {
    if (label[0] == 'M') {
        if (label[1] == 'R') {
            return 'M';                 // MRC
        }
        if (label[1] == '-') {
            return 'm';                 // M-
        }
        return 'p';                     // M+
    }
    return label[0];
}

void main(void) {
    char key;
    int i, j;
    const char *keys[4][6] = {
        {"O", "7", "8", "9", "x", "/"},
        {"^", "4", "5", "6", "-", "MRC"},
        {"%", "1", "2", "3", "+", "M-"},
        {"r", "0", ".", "=", "+", "M+"}};
    char rows[4] = {0x0E, 0x0D, 0x0B, 0x07};

    DDRA |= 0xF7;
    DDRC |= 0x0F;
    DDRD &= 0x00;

    lcd_init(16);
    memory = 0;
    last_key = 0;
    clear_all();
    show_screen();

    while (1) {
        for (i = 0; i < 4; i++) {
            PORTC = rows[i];
            delay_ms(40);
            for (j = 0; j < 6; j++) {
                if ((PIND & (1 << j)) == 0) {
                    key = key_code(keys[i][j]);
                    while ((PIND & (1 << j)) == 0) {
                        delay_ms(10);
                    }
                    handle_key(key);
                    show_screen();
                }
            }
        }
    }
}
