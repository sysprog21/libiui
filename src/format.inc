/*
 * Text formatter without printf
 *
 * Included once, by core.c. It formats integers, strings, characters and
 * fixed-point decimals with integer arithmetic only: no <stdio.h>, no double
 * arithmetic, no libm. A double argument is taken apart bit by bit, so even
 * "%.2f" costs no soft-float routine.
 *
 * Supported: flags - 0 + space #; width and precision (digits or *); length
 * modifiers hh h l ll z; conversions d i u x X o c s f F %. %e %g %a %p take
 * their argument and are copied to the output as written; an unknown
 * conversion is copied without taking one.
 *
 * Differences from printf, none of them reachable with the library's own
 * formats: width is clamped to 4000, the %f precision to 40, and %f prints
 * "inf" from 2^128 up. Below that it is exact: the integer part has 128 bits
 * and the fraction 192, with the rounding of glibc (to nearest, ties to even).
 */

#define IUI_FORMAT_MAX_FIELD 40

/* Where the output goes: count every byte, store those that fit */
typedef struct {
    char *buf;
    size_t size;
    size_t len;
} format_out;

static void out_char(format_out *o, char c)
{
    if (o->len + 1 < o->size)
        o->buf[o->len] = c;
    o->len++;
}

static void out_repeat(format_out *o, char c, size_t n)
{
    while (n--)
        out_char(o, c);
}

static void out_bytes(format_out *o, const char *s, size_t n)
{
    for (size_t i = 0; i < n; i++)
        out_char(o, s[i]);
}

/* Arguments: a va_list, or one float for iui_format_float() */
typedef struct {
    va_list ap;
    bool single;
    float value;
} format_args;

typedef struct {
    bool left, zero, plus, space, alt;
    int width;
    int precision; /* -1 = none */
    int length;    /* 0 int, 1 long, 2 long long, -1 short, -2 char, 3 size_t */
} format_spec;

/* Sign, digits and fill of a number: @prefix is the sign or 0x, @digits the
 * digits, @min_digits the zeros to put before them
 */
static void out_number(format_out *o,
                       const format_spec *s,
                       const char *prefix,
                       size_t prefix_len,
                       const char *digits,
                       size_t n,
                       size_t min_digits,
                       bool may_zero_pad)
{
    size_t zeros = n < min_digits ? min_digits - n : 0;
    size_t total = prefix_len + zeros + n;
    size_t pad = (size_t) s->width > total ? (size_t) s->width - total : 0;
    if (!s->left && !(s->zero && may_zero_pad))
        out_repeat(o, ' ', pad);
    out_bytes(o, prefix, prefix_len);
    if (!s->left && s->zero && may_zero_pad)
        out_repeat(o, '0', pad);
    out_repeat(o, '0', zeros);
    out_bytes(o, digits, n);
    if (s->left)
        out_repeat(o, ' ', pad);
}

static void format_integer(format_out *o,
                           const format_spec *s,
                           char conv,
                           bool neg,
                           uint64_t v)
{
    unsigned base = conv == 'o' ? 8u : (conv == 'x' || conv == 'X') ? 16u : 10u;
    const char *alphabet =
        conv == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
    char digits[24];
    size_t n = 0;
    if (v == 0 && s->precision != 0)
        digits[n++] = '0';
    while (v) {
        digits[n++] = alphabet[v % base];
        v /= base;
    }
    /* Reverse in place */
    for (size_t i = 0; i < n / 2; i++) {
        char t = digits[i];
        digits[i] = digits[n - 1 - i];
        digits[n - 1 - i] = t;
    }

    char prefix[2];
    size_t plen = 0;
    bool signed_conv = conv == 'd' || conv == 'i';
    if (signed_conv && neg)
        prefix[plen++] = '-';
    else if (signed_conv && s->plus)
        prefix[plen++] = '+';
    else if (signed_conv && s->space)
        prefix[plen++] = ' ';
    else if (s->alt && (conv == 'x' || conv == 'X') && n && digits[0] != '0') {
        prefix[plen++] = '0';
        prefix[plen++] = conv;
    }
    size_t min_digits = s->precision > 0 ? (size_t) s->precision : 0;
    /* %#o makes the first digit a zero */
    if (s->alt && conv == 'o' && (n == 0 || digits[0] != '0') &&
        min_digits < n + 1)
        min_digits = n + 1;
    /* A precision turns the 0 flag off, as in printf */
    out_number(o, s, prefix, plen, digits, n, min_digits, s->precision < 0);
}

/* A binary value mant * 2^e2, taken from a float or a double */
typedef struct {
    bool neg;
    bool special; /* infinity or NaN */
    bool nan;
    uint64_t mant;
    int e2;
} binary_value;

static binary_value decode_double_bits(uint64_t bits)
{
    binary_value b = {.neg = (bits >> 63) != 0};
    unsigned exp = (unsigned) ((bits >> 52) & 0x7FF);
    uint64_t frac = bits & (((uint64_t) 1 << 52) - 1);
    if (exp == 0x7FF) {
        b.special = true;
        b.nan = frac != 0;
    } else if (exp == 0) {
        b.mant = frac;
        b.e2 = -1074;
    } else {
        b.mant = frac | ((uint64_t) 1 << 52);
        b.e2 = (int) exp - 1075;
    }
    return b;
}

static binary_value decode_float_bits(uint32_t bits)
{
    binary_value b = {.neg = (bits >> 31) != 0};
    unsigned exp = (bits >> 23) & 0xFFu;
    uint32_t frac = bits & 0x7FFFFFu;
    if (exp == 0xFF) {
        b.special = true;
        b.nan = frac != 0;
    } else if (exp == 0) {
        b.mant = frac;
        b.e2 = -149;
    } else {
        b.mant = frac | (1u << 23);
        b.e2 = (int) exp - 150;
    }
    return b;
}

static unsigned bit_length(uint64_t v)
{
    unsigned n = 0;
    while (v) {
        n++;
        v >>= 1;
    }
    return n;
}

/* Exact arithmetic on the parts of a binary value: the integer part is four
 * 32-bit limbs (below 2^128, so every finite float), the fraction is six limbs
 * (192 bits, most significant first). Limbs keep every operation within 64-bit
 * integers.
 */
#define FORMAT_INT_LIMBS 4
#define FORMAT_FRAC_LIMBS 6
#define FORMAT_FRAC_BITS (32 * FORMAT_FRAC_LIMBS)

/* Divide the integer limbs (least significant first) by ten, return the rest */
static unsigned limbs_div10(uint32_t *v)
{
    uint64_t rem = 0;
    for (int i = FORMAT_INT_LIMBS - 1; i >= 0; i--) {
        uint64_t cur = (rem << 32) | v[i];
        v[i] = (uint32_t) (cur / 10u);
        rem = cur % 10u;
    }
    return (unsigned) rem;
}

static bool limbs_zero(const uint32_t *v)
{
    for (int i = 0; i < FORMAT_INT_LIMBS; i++) {
        if (v[i])
            return false;
    }
    return true;
}

/* Decimal digits of the integer limbs, most significant first; returns how many
 * (destroys @v)
 */
static size_t limbs_decimal(uint32_t *v, char *out)
{
    char rev[40];
    size_t n = 0;
    do {
        rev[n++] = (char) ('0' + limbs_div10(v));
    } while (!limbs_zero(v));
    for (size_t i = 0; i < n; i++)
        out[i] = rev[n - 1 - i];
    return n;
}

static void limbs_increment(uint32_t *v)
{
    for (int i = 0; i < FORMAT_INT_LIMBS; i++) {
        if (++v[i])
            break;
    }
}

/* Multiply the fraction by ten and return the digit that moves into the
 * integer part
 */
static unsigned frac_times_ten(uint32_t *f)
{
    uint64_t carry = 0;
    for (int i = FORMAT_FRAC_LIMBS - 1; i >= 0; i--) {
        uint64_t cur = (uint64_t) f[i] * 10u + carry;
        f[i] = (uint32_t) cur;
        carry = cur >> 32;
    }
    return (unsigned) carry;
}

static void format_fixed(format_out *o,
                         const format_spec *s,
                         char conv,
                         binary_value b)
{
    int prec = s->precision < 0 ? 6 : s->precision;
    if (prec > IUI_FORMAT_MAX_FIELD)
        prec = IUI_FORMAT_MAX_FIELD;

    char prefix[1];
    size_t plen = 0;
    if (b.neg)
        prefix[plen++] = '-';
    else if (s->plus)
        prefix[plen++] = '+';
    else if (s->space)
        prefix[plen++] = ' ';

    char text[48 + IUI_FORMAT_MAX_FIELD];
    size_t n = 0;

    if (b.special || (b.mant && b.e2 >= 0 && bit_length(b.mant) + b.e2 > 128)) {
        /* Infinity, NaN, and magnitudes past 2^128 */
        const char *word = b.nan ? "nan" : "inf";
        for (size_t i = 0; i < 3; i++)
            text[n++] = conv == 'F' ? (char) (word[i] - 'a' + 'A') : word[i];
        format_spec plain = *s;
        out_number(o, &plain, prefix, plen, text, n, 0, false);
        return;
    }

    /* value = ip + frac / 2^192 */
    uint32_t ip[FORMAT_INT_LIMBS] = {0};
    uint32_t frac[FORMAT_FRAC_LIMBS] = {0};
    bool sticky = false; /* nonzero bits below the 192nd were dropped */
    if (b.mant && b.e2 >= 0) {
        /* mant << e2, bit by bit */
        for (int j = 0; j < 64; j++) {
            int at = j + b.e2;
            if ((b.mant >> j) & 1u)
                ip[at / 32] |= (uint32_t) 1 << (at % 32);
        }
    } else if (b.mant) {
        int sh = -b.e2;
        for (int j = 0; j < 64; j++) {
            if (!((b.mant >> j) & 1u))
                continue;
            int at = j - sh; /* weight 2^at */
            if (at >= 0)
                ip[at / 32] |= (uint32_t) 1 << (at % 32);
            else if (-at - 1 < FORMAT_FRAC_BITS)
                frac[(-at - 1) / 32] |= (uint32_t) 1 << (31 - (-at - 1) % 32);
            else
                sticky = true;
        }
    }

    /* Fraction digits */
    char fd[IUI_FORMAT_MAX_FIELD];
    for (int i = 0; i < prec; i++)
        fd[i] = (char) ('0' + frac_times_ten(frac));

    /* Round half to even on what is left */
    bool rest_nonzero = sticky;
    for (int i = 1; i < FORMAT_FRAC_LIMBS; i++)
        rest_nonzero = rest_nonzero || frac[i];
    bool up;
    if (frac[0] != 0x80000000u)
        up = frac[0] > 0x80000000u;
    else if (rest_nonzero)
        up = true;
    else
        up = ((prec ? fd[prec - 1] - '0' : (int) (ip[0] & 1u)) & 1) != 0;
    if (up) {
        int i = prec - 1;
        while (i >= 0 && fd[i] == '9')
            fd[i--] = '0';
        if (i >= 0)
            fd[i]++;
        else
            limbs_increment(ip);
    }

    n = limbs_decimal(ip, text);
    if (prec > 0 || s->alt)
        text[n++] = '.';
    for (int i = 0; i < prec; i++)
        text[n++] = fd[i];
    out_number(o, s, prefix, plen, text, n, 0, true);
}

static void format_string(format_out *o, const format_spec *s, const char *str)
{
    if (!str)
        str = "(null)";
    size_t n = 0;
    while ((s->precision < 0 || n < (size_t) s->precision) && str[n])
        n++;
    size_t pad = (size_t) s->width > n ? (size_t) s->width - n : 0;
    if (!s->left)
        out_repeat(o, ' ', pad);
    out_bytes(o, str, n);
    if (s->left)
        out_repeat(o, ' ', pad);
}

static int format_int_arg(format_args *a, int fallback)
{
    return a->single ? fallback : va_arg(a->ap, int);
}

static uint64_t format_unsigned_arg(format_args *a, const format_spec *s)
{
    if (a->single)
        return 0;
    switch (s->length) {
    case 1:
        return va_arg(a->ap, unsigned long);
    case 2:
        return va_arg(a->ap, unsigned long long);
    case 3:
        return va_arg(a->ap, size_t);
    case -1:
        return (unsigned short) va_arg(a->ap, unsigned);
    case -2:
        return (unsigned char) va_arg(a->ap, unsigned);
    default:
        return va_arg(a->ap, unsigned);
    }
}

static int64_t format_signed_arg(format_args *a, const format_spec *s)
{
    if (a->single)
        return 0;
    switch (s->length) {
    case 1:
        return va_arg(a->ap, long);
    case 2:
        return va_arg(a->ap, long long);
    case 3:
        return (int64_t) va_arg(a->ap, size_t);
    case -1:
        return (short) va_arg(a->ap, int);
    case -2:
        return (signed char) va_arg(a->ap, int);
    default:
        return va_arg(a->ap, int);
    }
}

static binary_value format_float_arg(format_args *a)
{
    if (a->single) {
        uint32_t bits;
        memcpy(&bits, &a->value, sizeof(bits));
        return decode_float_bits(bits);
    }
    /* A double is only ever read as bits, never computed with */
    double d = va_arg(a->ap, double);
    uint64_t bits;
    memcpy(&bits, &d, sizeof(bits));
    return decode_double_bits(bits);
}

static size_t format_run(char *buf,
                         size_t size,
                         const char *fmt,
                         format_args *a)
{
    format_out o = {buf, size, 0};
    while (*fmt) {
        if (*fmt != '%') {
            out_char(&o, *fmt++);
            continue;
        }
        const char *start = fmt++;
        format_spec s = {.precision = -1};
        for (;; fmt++) {
            if (*fmt == '-')
                s.left = true;
            else if (*fmt == '0')
                s.zero = true;
            else if (*fmt == '+')
                s.plus = true;
            else if (*fmt == ' ')
                s.space = true;
            else if (*fmt == '#')
                s.alt = true;
            else
                break;
        }
        if (*fmt == '*') {
            int w = format_int_arg(a, 0);
            if (w < 0) {
                s.left = true;
                w = w == INT_MIN ? INT_MAX : -w;
            }
            s.width = w;
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') {
                if (s.width < 1000000)
                    s.width = s.width * 10 + (*fmt - '0');
                fmt++;
            }
        }
        if (*fmt == '.') {
            fmt++;
            s.precision = 0;
            if (*fmt == '*') {
                int p = format_int_arg(a, 0);
                s.precision = p < 0 ? -1 : p;
                fmt++;
            } else {
                while (*fmt >= '0' && *fmt <= '9') {
                    if (s.precision < 1000000)
                        s.precision = s.precision * 10 + (*fmt - '0');
                    fmt++;
                }
            }
        }
        if (s.precision > IUI_FORMAT_MAX_FIELD * 100)
            s.precision = IUI_FORMAT_MAX_FIELD * 100;
        if (s.width > IUI_FORMAT_MAX_FIELD * 100)
            s.width = IUI_FORMAT_MAX_FIELD * 100;
        if (*fmt == 'h') {
            s.length = -1;
            fmt++;
            if (*fmt == 'h') {
                s.length = -2;
                fmt++;
            }
        } else if (*fmt == 'l') {
            s.length = 1;
            fmt++;
            if (*fmt == 'l') {
                s.length = 2;
                fmt++;
            }
        } else if (*fmt == 'z') {
            s.length = 3;
            fmt++;
        }

        char conv = *fmt;
        switch (conv) {
        case '%':
            out_char(&o, '%');
            fmt++;
            break;
        case 'd':
        case 'i': {
            int64_t v = format_signed_arg(a, &s);
            format_integer(&o, &s, conv, v < 0,
                           v < 0 ? (uint64_t) 0 - (uint64_t) v : (uint64_t) v);
            fmt++;
            break;
        }
        case 'u':
        case 'x':
        case 'X':
        case 'o':
            format_integer(&o, &s, conv, false, format_unsigned_arg(a, &s));
            fmt++;
            break;
        case 'c': {
            char c = (char) format_int_arg(a, 0);
            size_t pad = s.width > 1 ? (size_t) s.width - 1 : 0;
            if (!s.left)
                out_repeat(&o, ' ', pad);
            out_char(&o, c);
            if (s.left)
                out_repeat(&o, ' ', pad);
            fmt++;
            break;
        }
        case 's':
            format_string(&o, &s, a->single ? "" : va_arg(a->ap, const char *));
            fmt++;
            break;
        case 'f':
        case 'F':
            format_fixed(&o, &s, conv, format_float_arg(a));
            fmt++;
            break;
        case 'p':
            /* Not supported: keep the argument list in step, print the spec */
            if (!a->single)
                (void) va_arg(a->ap, void *);
            out_bytes(&o, start, (size_t) (fmt - start) + 1);
            fmt++;
            break;
        case 'e':
        case 'E':
        case 'g':
        case 'G':
        case 'a':
        case 'A':
            /* Not supported: keep the argument list in step, print the spec */
            (void) format_float_arg(a);
            out_bytes(&o, start, (size_t) (fmt - start) + 1);
            fmt++;
            break;
        default:
            /* Unknown or truncated spec: copy it as it is */
            out_bytes(&o, start, (size_t) (fmt - start));
            break;
        }
    }
    if (size > 0)
        buf[o.len < size ? o.len : size - 1] = '\0';
    return o.len;
}

size_t iui_vformat(char *buf, size_t size, const char *fmt, va_list ap)
{
    format_args a;
    a.single = false;
    a.value = 0.f;
    va_copy(a.ap, ap);
    size_t n = format_run(buf, size, fmt, &a);
    va_end(a.ap);
    return n;
}

size_t iui_format(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    size_t n = iui_vformat(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

size_t iui_format_float(char *buf, size_t size, const char *fmt, float value)
{
    format_args a;
    memset(&a, 0, sizeof(a));
    a.single = true;
    a.value = value;
    return format_run(buf, size, fmt, &a);
}
