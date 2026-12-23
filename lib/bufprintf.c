/* SPDX-License-Identifier: Apache-2.0 */

#include <float.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include <seider/sprintf.h>

#if defined(__WCHAR_TYPE__)
typedef __WCHAR_TYPE__ seider_wchar_t;
#else
typedef int seider_wchar_t;
#endif
#define FMT_LEFT 0x01u
#define FMT_PLUS 0x02u
#define FMT_SPACE 0x04u
#define FMT_ALT 0x08u
#define FMT_ZERO 0x10u

#define LEN_NONE 0
#define LEN_HH 1
#define LEN_H 2
#define LEN_L 3
#define LEN_LL 4
#define LEN_J 5
#define LEN_Z 6
#define LEN_T 7
#define LEN_BIG_L 8

/* An x87 extended-precision value needs at most 11514 decimal digits when
 * represented as mantissa * 5^k, which fits comfortably in 1280 limbs. */
#define BIG_LIMBS 1280
#define BIG_DIGITS (BIG_LIMBS * 9)

struct out_buf {
    char  *buf;
    size_t cap;
    size_t pos;
    int    overflow;
};

static size_t add_saturating(size_t a, size_t b) {
    if (a > (size_t) -1 - b)
        return (size_t) -1;
    return a + b;
}

static void out_add_count(struct out_buf *out, size_t count) {
    if (out->overflow || out->pos > (size_t) -1 - count) {
        out->pos = (size_t) -1;
        out->overflow = 1;
        return;
    }
    out->pos += count;
}

static void out_write(struct out_buf *out, const char *data, size_t len) {
    size_t start = out->pos;
    size_t available;
    size_t copy;
    size_t i;

    if (len == 0)
        return;
    out_add_count(out, len);
    if (out->cap > 1 && start < out->cap - 1) {
        available = out->cap - 1 - start;
        copy = len < available ? len : available;
        for (i = 0; i < copy; i++)
            out->buf[start + i] = data[i];
    }
}

static void out_repeat(struct out_buf *out, char c, size_t count) {
    size_t start = out->pos;
    size_t available;
    size_t fill;
    size_t i;

    if (count == 0)
        return;
    out_add_count(out, count);
    if (out->cap > 1 && start < out->cap - 1) {
        available = out->cap - 1 - start;
        fill = count < available ? count : available;
        for (i = 0; i < fill; i++)
            out->buf[start + i] = c;
    }
}

static void out_putc(struct out_buf *out, char c) { out_write(out, &c, 1); }

static int out_finish(struct out_buf *out) {
    size_t nul;

    if (out->overflow) {
        if (out->cap > 0 && out->cap != (size_t) -1 && out->buf != NULL)
            out->buf[out->cap - 1] = '\0';
        return -1;
    }
    if (out->cap > 0 && out->buf != NULL) {
        nul = out->pos < out->cap - 1 ? out->pos : out->cap - 1;
        out->buf[nul] = '\0';
    }
    if (out->pos > (size_t) INT_MAX)
        return -1;
    return (int) out->pos;
}

static size_t parse_decimal(const char **cursor) {
    const char *p = *cursor;
    size_t      value = 0;

    while (*p >= '0' && *p <= '9') {
        unsigned int digit = (unsigned int) (*p - '0');
        if (value > ((size_t) INT_MAX - digit) / 10u)
            value = (size_t) INT_MAX;
        else
            value = value * 10u + digit;
        p++;
    }
    *cursor = p;
    return value;
}

static size_t format_digits(uintmax_t value, unsigned int base, int uppercase, char *buf) {
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    size_t      len = 0;

    do {
        buf[len] = digits[(unsigned int) (value % base)];
        len++;
        value /= base;
    } while (value != 0);
    return len;
}

static void format_number(struct out_buf *out, uintmax_t value, int negative, unsigned int base, int uppercase,
                          unsigned int flags, size_t width, int precision_set, size_t precision) {
    char        digits[sizeof(uintmax_t) * CHAR_BIT + 1u];
    const char *prefix = "";
    size_t      prefix_len = 0;
    char        prefix_char = 0;
    size_t      digits_len = 0;
    size_t      zero_precision_pad = 0;
    size_t      total;
    size_t      pad;
    size_t      zero_width_pad = 0;
    char        sign = 0;
    size_t      i;

    if (negative)
        sign = '-';
    else if ((flags & FMT_PLUS) != 0)
        sign = '+';
    else if ((flags & FMT_SPACE) != 0)
        sign = ' ';

    if (!(value == 0 && precision_set && precision == 0))
        digits_len = format_digits(value, base, uppercase, digits);

    if (base == 8 && (flags & FMT_ALT) != 0) {
        if (digits_len == 0) {
            digits[0] = '0';
            digits_len = 1;
        } else if (value != 0 && (!precision_set || precision <= digits_len)) {
            prefix_char = '0';
        }
    } else if (base == 16 && (flags & FMT_ALT) != 0 && value != 0) {
        prefix = uppercase ? "0X" : "0x";
        prefix_len = 2;
    } else if (base == 2 && (flags & FMT_ALT) != 0 && value != 0) {
        prefix = uppercase ? "0B" : "0b";
        prefix_len = 2;
    }

    if (precision_set && precision > digits_len)
        zero_precision_pad = precision - digits_len;

    total = add_saturating(0, sign != 0 ? 1u : 0u);
    total = add_saturating(total, prefix_len);
    total = add_saturating(total, prefix_char != 0 ? 1u : 0u);
    total = add_saturating(total, zero_precision_pad);
    total = add_saturating(total, digits_len);
    pad = width > total ? width - total : 0;

    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) != 0 && !precision_set)
        zero_width_pad = pad;
    if ((flags & FMT_LEFT) == 0 && zero_width_pad == 0)
        out_repeat(out, ' ', pad);
    if (sign != 0)
        out_putc(out, sign);
    if (prefix_len > 0)
        out_write(out, prefix, prefix_len);
    if (prefix_char != 0)
        out_putc(out, prefix_char);
    if (zero_width_pad > 0)
        out_repeat(out, '0', zero_width_pad);
    if (zero_precision_pad > 0)
        out_repeat(out, '0', zero_precision_pad);
    for (i = digits_len; i > 0; i--)
        out_putc(out, digits[i - 1]);
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static void format_text(struct out_buf *out, const char *text, size_t len, unsigned int flags, size_t width) {
    size_t pad = width > len ? width - len : 0;

    if ((flags & FMT_LEFT) == 0)
        out_repeat(out, ' ', pad);
    out_write(out, text, len);
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static uint32_t wide_next_codepoint(const seider_wchar_t *text, size_t *index) {
    uint32_t first = (uint32_t) text[*index];

    (*index)++;
    if (sizeof(seider_wchar_t) == 2 && first >= 0xD800u && first <= 0xDBFFu) {
        uint32_t second = (uint32_t) text[*index];

        if (second >= 0xDC00u && second <= 0xDFFFu) {
            (*index)++;
            return 0x10000u + ((first - 0xD800u) << 10) + (second - 0xDC00u);
        }
    }
    return first;
}

static size_t utf8_encode_codepoint(uint32_t codepoint, char *out) {
    if (codepoint > 0x10FFFFu || (codepoint >= 0xD800u && codepoint <= 0xDFFFu))
        codepoint = 0xFFFDu;
    if (codepoint <= 0x7Fu) {
        out[0] = (char) codepoint;
        return 1;
    }
    if (codepoint <= 0x7FFu) {
        out[0] = (char) (0xC0u | (codepoint >> 6));
        out[1] = (char) (0x80u | (codepoint & 0x3Fu));
        return 2;
    }
    if (codepoint <= 0xFFFFu) {
        out[0] = (char) (0xE0u | (codepoint >> 12));
        out[1] = (char) (0x80u | ((codepoint >> 6) & 0x3Fu));
        out[2] = (char) (0x80u | (codepoint & 0x3Fu));
        return 3;
    }
    out[0] = (char) (0xF0u | (codepoint >> 18));
    out[1] = (char) (0x80u | ((codepoint >> 12) & 0x3Fu));
    out[2] = (char) (0x80u | ((codepoint >> 6) & 0x3Fu));
    out[3] = (char) (0x80u | (codepoint & 0x3Fu));
    return 4;
}

static void format_wide_string(struct out_buf *out, const seider_wchar_t *text, unsigned int flags, size_t width,
                               int precision_set, size_t precision) {
    size_t index = 0;
    size_t total = 0;
    size_t pad;
    size_t emitted = 0;

    while (text[index] != 0) {
        char     encoded[4];
        size_t   count;
        uint32_t codepoint = wide_next_codepoint(text, &index);

        count = utf8_encode_codepoint(codepoint, encoded);
        if (precision_set && total + count > precision)
            break;
        total += count;
    }
    pad = width > total ? width - total : 0;
    if ((flags & FMT_LEFT) == 0)
        out_repeat(out, ' ', pad);
    index = 0;
    while (text[index] != 0) {
        char     encoded[4];
        size_t   count;
        uint32_t codepoint = wide_next_codepoint(text, &index);

        count = utf8_encode_codepoint(codepoint, encoded);
        if (precision_set && emitted + count > precision)
            break;
        out_write(out, encoded, count);
        emitted += count;
    }
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static uint64_t double_to_bits(double value) {
    union {
        double   as_double;
        uint64_t as_uint;
    } converter;

    converter.as_double = value;
    return converter.as_uint;
}

static double bits_to_double(uint64_t bits) {
    union {
        double   as_double;
        uint64_t as_uint;
    } converter;

    converter.as_uint = bits;
    return converter.as_double;
}

static double make_infinity(void) {
    union {
        uint64_t as_uint;
        double   as_double;
    } converter;

    converter.as_uint = 0x7ff0000000000000ULL;
    return converter.as_double;
}

static double make_nan(void) {
    union {
        uint64_t as_uint;
        double   as_double;
    } converter;

    converter.as_uint = 0x7ff8000000000000ULL;
    return converter.as_double;
}

static void big_mul_small(uint32_t *limbs, size_t *count, uint32_t factor) {
    uint64_t carry = 0;
    size_t   i;

    for (i = 0; i < *count; i++) {
        uint64_t current = (uint64_t) limbs[i] * factor + carry;
        limbs[i] = (uint32_t) (current % 1000000000u);
        carry = current / 1000000000u;
    }
    while (carry != 0 && *count < BIG_LIMBS) {
        limbs[*count] = (uint32_t) (carry % 1000000000u);
        (*count)++;
        carry /= 1000000000u;
    }
}

static void prepare_decimal_digits(uint64_t mantissa, int exponent2, char *buffer, char **digits_out, size_t *len_out,
                                   size_t *scale_out) {
    uint32_t limbs[BIG_LIMBS];
    size_t   count = 0;
    size_t   scale = 0;
    size_t   pos;
    size_t   i;
    int      j;

    if (mantissa == 0) {
        buffer[0] = '0';
        *digits_out = buffer;
        *len_out = 1;
        *scale_out = 0;
        return;
    }

    do {
        limbs[count] = (uint32_t) (mantissa % 1000000000u);
        count++;
        mantissa /= 1000000000u;
    } while (mantissa != 0);

    if (exponent2 >= 0) {
        for (i = 0; i < (size_t) exponent2; i++)
            big_mul_small(limbs, &count, 2u);
    } else {
        scale = (size_t) (-exponent2);
        for (i = 0; i < scale; i++)
            big_mul_small(limbs, &count, 5u);
    }

    pos = BIG_DIGITS;
    buffer[pos] = '\0';
    for (i = 0; i < count; i++) {
        uint32_t limb = limbs[i];
        for (j = 0; j < 9; j++) {
            pos--;
            buffer[pos] = (char) ('0' + (limb % 10u));
            limb /= 10u;
        }
    }
    while (pos < BIG_DIGITS && buffer[pos] == '0')
        pos++;
    if (pos == BIG_DIGITS) {
        pos = BIG_DIGITS - 1;
        buffer[pos] = '0';
    }
    *digits_out = buffer + pos;
    *len_out = BIG_DIGITS - pos;
    *scale_out = scale;
}

static void format_float_special(struct out_buf *out, int negative, int uppercase, int is_nan, unsigned int flags,
                                 size_t width) {
    const char *text = is_nan ? (uppercase ? "NAN" : "nan") : (uppercase ? "INF" : "inf");
    char        sign = 0;
    size_t      total;
    size_t      pad;

    if (negative)
        sign = '-';
    else if ((flags & FMT_PLUS) != 0)
        sign = '+';
    else if ((flags & FMT_SPACE) != 0)
        sign = ' ';
    total = sign != 0 ? 4u : 3u;
    pad = width > total ? width - total : 0;
    if ((flags & FMT_LEFT) == 0)
        out_repeat(out, ' ', pad);
    if (sign != 0)
        out_putc(out, sign);
    out_write(out, text, 3);
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static int should_round_up(const char *digits, size_t len, size_t keep) {
    char   dropped;
    size_t i;

    if (keep >= len)
        return 0;
    dropped = digits[keep];
    if (dropped > '5')
        return 1;
    if (dropped < '5')
        return 0;
    for (i = keep + 1; i < len; i++) {
        if (digits[i] != '0')
            return 1;
    }
    return ((digits[keep - 1] - '0') & 1) != 0;
}

static void round_significant(char *digits, size_t len, size_t keep, size_t *out_len, int *exp_adjust) {
    size_t i;

    *exp_adjust = 0;
    if (keep >= len) {
        *out_len = len;
        return;
    }
    *out_len = keep;
    if (should_round_up(digits, len, keep)) {
        i = keep;
        while (i > 0 && digits[i - 1] == '9') {
            digits[i - 1] = '0';
            i--;
        }
        if (i == 0) {
            digits[0] = '1';
            *exp_adjust = 1;
        } else {
            digits[i - 1]++;
        }
    }
}

static char fixed_frac_digit(const char *digits, size_t d, size_t k, size_t index) {
    if (k > d) {
        size_t leading = k - d;

        if (index < leading)
            return '0';
        return digits[index - leading];
    }
    if (index >= k)
        return '0';
    return digits[d - k + index];
}

static void fixed_set_frac_digit(char *digits, size_t d, size_t k, size_t index, char value) {
    if (k > d) {
        size_t leading = k - d;

        if (index < leading)
            return;
        digits[index - leading] = value;
    } else if (index < k) {
        digits[d - k + index] = value;
    }
}

static void format_fixed_decimal(struct out_buf *out, char *digits, size_t d, size_t k, int negative,
                                 unsigned int flags, size_t width, size_t precision) {
    size_t raw_int_len = d > k ? d - k : 0;
    size_t i;
    int    carry_out = 0;
    int    int_round_one = 0;
    int    marker_set = 0;
    size_t marker = 0;
    size_t int_out_len;
    char   sign = 0;
    size_t total;
    size_t pad;

    if (precision < k) {
        char dropped = fixed_frac_digit(digits, d, k, precision);
        int  round_up = 0;

        if (dropped > '5') {
            round_up = 1;
        } else if (dropped == '5') {
            int later_nonzero = 0;

            for (i = precision + 1; i < k; i++) {
                if (fixed_frac_digit(digits, d, k, i) != '0') {
                    later_nonzero = 1;
                    break;
                }
            }
            if (later_nonzero) {
                round_up = 1;
            } else {
                char last;

                if (precision > 0)
                    last = fixed_frac_digit(digits, d, k, precision - 1);
                else
                    last = raw_int_len > 0 ? digits[raw_int_len - 1] : '0';
                if (((last - '0') & 1) != 0)
                    round_up = 1;
            }
        }
        if (round_up) {
            int carry_integer = 1;

            for (i = precision; i > 0; i--) {
                size_t position = i - 1;
                char   current = fixed_frac_digit(digits, d, k, position);

                if (current < '9') {
                    size_t zero_index;

                    if (k > d && position < k - d) {
                        marker_set = 1;
                        marker = position;
                    } else {
                        fixed_set_frac_digit(digits, d, k, position, (char) (current + 1));
                    }
                    for (zero_index = position + 1; zero_index < precision; zero_index++)
                        fixed_set_frac_digit(digits, d, k, zero_index, '0');
                    carry_integer = 0;
                    break;
                }
            }
            if (carry_integer) {
                size_t zero_index;

                for (zero_index = 0; zero_index < precision; zero_index++)
                    fixed_set_frac_digit(digits, d, k, zero_index, '0');
                if (raw_int_len > 0) {
                    size_t index = raw_int_len;
                    int    carry = 1;

                    while (index > 0) {
                        index--;
                        if (digits[index] < '9') {
                            digits[index]++;
                            carry = 0;
                            break;
                        }
                        digits[index] = '0';
                    }
                    if (carry)
                        carry_out = 1;
                } else {
                    int_round_one = 1;
                }
            }
        }
    }

    if (negative)
        sign = '-';
    else if ((flags & FMT_PLUS) != 0)
        sign = '+';
    else if ((flags & FMT_SPACE) != 0)
        sign = ' ';

    if (raw_int_len > 0)
        int_out_len = raw_int_len + (carry_out ? 1u : 0u);
    else
        int_out_len = 1;

    total = add_saturating(0, sign != 0 ? 1u : 0u);
    total = add_saturating(total, int_out_len);
    total = add_saturating(total, (precision > 0 || (flags & FMT_ALT) != 0) ? 1u : 0u);
    total = add_saturating(total, precision);
    pad = width > total ? width - total : 0;

    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) == 0)
        out_repeat(out, ' ', pad);
    if (sign != 0)
        out_putc(out, sign);
    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) != 0)
        out_repeat(out, '0', pad);
    if (carry_out) {
        out_putc(out, '1');
        for (i = 0; i < raw_int_len; i++)
            out_putc(out, digits[i]);
    } else if (raw_int_len > 0) {
        for (i = 0; i < raw_int_len; i++)
            out_putc(out, digits[i]);
    } else {
        out_putc(out, int_round_one ? '1' : '0');
    }
    if (precision > 0 || (flags & FMT_ALT) != 0)
        out_putc(out, '.');
    if (precision > 0) {
        if (marker_set) {
            for (i = 0; i < precision; i++)
                out_putc(out, i == marker ? '1' : '0');
        } else {
            size_t actual = precision < k ? precision : k;

            for (i = 0; i < actual; i++)
                out_putc(out, fixed_frac_digit(digits, d, k, i));
            if (precision > k)
                out_repeat(out, '0', precision - k);
        }
    }
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static size_t exponent_length(int64_t exponent, int minimum_digits) {
    uint64_t magnitude = exponent < 0 ? (uint64_t) (-(exponent + 1)) + 1u : (uint64_t) exponent;
    size_t   digits = 0;

    do {
        digits++;
        magnitude /= 10u;
    } while (magnitude != 0);
    if (digits < (size_t) minimum_digits)
        digits = (size_t) minimum_digits;
    return digits + 2u;
}

static void write_float_exponent(struct out_buf *out, char letter, int64_t exponent, int minimum_digits) {
    char     digits[24];
    size_t   len = 0;
    uint64_t magnitude = exponent < 0 ? (uint64_t) (-(exponent + 1)) + 1u : (uint64_t) exponent;

    out_putc(out, letter);
    out_putc(out, exponent < 0 ? '-' : '+');
    do {
        digits[len] = (char) ('0' + (magnitude % 10u));
        len++;
        magnitude /= 10u;
    } while (magnitude != 0);
    while (len < (size_t) minimum_digits) {
        digits[len] = '0';
        len++;
    }
    while (len > 0) {
        len--;
        out_putc(out, digits[len]);
    }
}

static void format_e_core(struct out_buf *out, const char *sig, size_t sig_len, size_t precision_after,
                          int64_t exponent, int uppercase, unsigned int flags, size_t width, int strip_trailing,
                          int negative) {
    size_t show_frac = precision_after;
    size_t available_frac = sig_len > 1 ? sig_len - 1 : 0;
    char   sign = 0;
    int    has_point;
    size_t exp_len = exponent_length(exponent, 2);
    size_t total;
    size_t pad;
    size_t i;

    if (strip_trailing && (flags & FMT_ALT) == 0) {
        size_t last = sig_len;
        while (last > 1 && sig[last - 1] == '0')
            last--;
        show_frac = last > 1 ? last - 1 : 0;
    }

    if (negative)
        sign = '-';
    else if ((flags & FMT_PLUS) != 0)
        sign = '+';
    else if ((flags & FMT_SPACE) != 0)
        sign = ' ';

    has_point = show_frac > 0 || (flags & FMT_ALT) != 0;
    total = add_saturating(0, sign != 0 ? 1u : 0u);
    total = add_saturating(total, 1u);
    total = add_saturating(total, has_point ? 1u : 0u);
    total = add_saturating(total, show_frac);
    total = add_saturating(total, exp_len);
    pad = width > total ? width - total : 0;

    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) == 0)
        out_repeat(out, ' ', pad);
    if (sign != 0)
        out_putc(out, sign);
    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) != 0)
        out_repeat(out, '0', pad);
    out_putc(out, sig[0]);
    if (has_point)
        out_putc(out, '.');
    if (show_frac > 0) {
        if (show_frac <= available_frac) {
            for (i = 0; i < show_frac; i++)
                out_putc(out, sig[1 + i]);
        } else {
            for (i = 0; i < available_frac; i++)
                out_putc(out, sig[1 + i]);
            out_repeat(out, '0', show_frac - available_frac);
        }
    }
    write_float_exponent(out, uppercase ? 'E' : 'e', exponent, 2);
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static void format_scientific_decimal(struct out_buf *out, char *digits, size_t d, size_t k, int negative,
                                      int uppercase, unsigned int flags, size_t width, size_t precision) {
    size_t  keep = precision + 1u;
    int64_t exponent = (int64_t) d - (int64_t) k - 1;
    size_t  sig_len;
    int     exp_adjust;

    round_significant(digits, d, keep, &sig_len, &exp_adjust);
    exponent += exp_adjust;
    format_e_core(out, digits, sig_len, precision, exponent, uppercase, flags, width, 0, negative);
}

static void format_general_decimal(struct out_buf *out, char *digits, size_t d, size_t k, int negative, int uppercase,
                                   unsigned int flags, size_t width, size_t precision) {
    size_t      p = precision == 0 ? 1u : precision;
    int64_t     initial_exp = (int64_t) d - (int64_t) k - 1;
    size_t      sig_len;
    int         exp_adjust;
    const char *sig;
    int64_t     exponent;
    int         use_e;

    round_significant(digits, d, p, &sig_len, &exp_adjust);
    sig = digits;
    exponent = initial_exp + exp_adjust;
    use_e = exponent < -4 || (exponent >= 0 && (uintmax_t) exponent >= (uintmax_t) p);

    if (use_e) {
        format_e_core(out, sig, sig_len, p - 1u, exponent, uppercase, flags, width, 1, negative);
        return;
    }

    {
        size_t int_digits = exponent >= 0 ? (size_t) (exponent + 1) : 0;
        size_t leading_zeros = exponent < 0 ? (size_t) (-exponent - 1) : 0;
        size_t sig_frac_start = int_digits;
        size_t available_sig_frac = 0;
        size_t frac_total;
        size_t trailing_zeros;
        size_t show_frac;
        int    strip = (flags & FMT_ALT) == 0;
        char   sign = 0;
        int    has_point;
        size_t total;
        size_t pad;
        size_t i;

        if (exponent < 0) {
            sig_frac_start = 0;
            available_sig_frac = sig_len;
        } else if (sig_len > int_digits) {
            available_sig_frac = sig_len - int_digits;
        }
        frac_total = add_saturating(leading_zeros, p - int_digits);

        trailing_zeros = frac_total;
        if (strip) {
            size_t last_nz = sig_len;
            while (last_nz > sig_frac_start && sig[last_nz - 1] == '0')
                last_nz--;
            if (last_nz > sig_frac_start) {
                size_t last_index = last_nz - 1u;
                trailing_zeros = (p - 1u) - last_index;
                if (trailing_zeros > frac_total)
                    trailing_zeros = frac_total;
            }
            show_frac = frac_total - trailing_zeros;
        } else {
            show_frac = frac_total;
        }

        if (negative)
            sign = '-';
        else if ((flags & FMT_PLUS) != 0)
            sign = '+';
        else if ((flags & FMT_SPACE) != 0)
            sign = ' ';

        has_point = show_frac > 0 || (flags & FMT_ALT) != 0;
        total = add_saturating(0, sign != 0 ? 1u : 0u);
        total = add_saturating(total, int_digits > 0 ? int_digits : 1u);
        total = add_saturating(total, has_point ? 1u : 0u);
        total = add_saturating(total, show_frac);
        pad = width > total ? width - total : 0;

        if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) == 0)
            out_repeat(out, ' ', pad);
        if (sign != 0)
            out_putc(out, sign);
        if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) != 0)
            out_repeat(out, '0', pad);
        if (int_digits == 0) {
            out_putc(out, '0');
        } else {
            for (i = 0; i < int_digits; i++) {
                if (i < sig_len)
                    out_putc(out, sig[i]);
                else
                    out_putc(out, '0');
            }
        }
        if (has_point)
            out_putc(out, '.');
        if (show_frac > 0) {
            if (strip) {
                for (i = 0; i < show_frac; i++) {
                    if (exponent < 0 && i < leading_zeros) {
                        out_putc(out, '0');
                    } else {
                        size_t sig_index = exponent < 0 ? i - leading_zeros : int_digits + i;
                        if (sig_index < sig_len)
                            out_putc(out, sig[sig_index]);
                        else
                            out_putc(out, '0');
                    }
                }
            } else {
                if (exponent < 0)
                    out_repeat(out, '0', leading_zeros);
                for (i = sig_frac_start; i < sig_len; i++)
                    out_putc(out, sig[i]);
                if (frac_total > leading_zeros + available_sig_frac)
                    out_repeat(out, '0', frac_total - leading_zeros - available_sig_frac);
            }
        }
        if ((flags & FMT_LEFT) != 0)
            out_repeat(out, ' ', pad);
    }
}

static void format_decimal_parts(struct out_buf *out, int negative, uint64_t mantissa, int exponent2, char conv,
                                 unsigned int flags, size_t width, int precision_set, size_t precision) {
    int    uppercase = conv == 'F' || conv == 'E' || conv == 'G';
    char   digitbuf[BIG_DIGITS + 1];
    char  *digits;
    size_t d;
    size_t k;
    size_t p;

    prepare_decimal_digits(mantissa, exponent2, digitbuf, &digits, &d, &k);
    p = precision_set ? precision : 6u;
    if (conv == 'f' || conv == 'F') {
        format_fixed_decimal(out, digits, d, k, negative, flags, width, p);
    } else if (conv == 'e' || conv == 'E') {
        format_scientific_decimal(out, digits, d, k, negative, uppercase, flags, width, p);
    } else {
        format_general_decimal(out, digits, d, k, negative, uppercase, flags, width, p);
    }
}

static void format_float_decimal(struct out_buf *out, double value, char conv, unsigned int flags, size_t width,
                                 int precision_set, size_t precision) {
    uint64_t     bits = double_to_bits(value);
    int          negative = (int) (bits >> 63);
    unsigned int exponent_bits = (unsigned int) ((bits >> 52) & 0x7ffu);
    uint64_t     fraction = bits & ((1ULL << 52) - 1u);
    int          uppercase = conv == 'F' || conv == 'E' || conv == 'G';
    uint64_t     mantissa;
    int          exponent2;

    if (exponent_bits == 0x7ffu) {
        format_float_special(out, negative, uppercase, fraction != 0, flags, width);
        return;
    }
    if (exponent_bits == 0) {
        mantissa = fraction;
        exponent2 = -1074;
    } else {
        mantissa = (1ULL << 52) | fraction;
        exponent2 = (int) exponent_bits - 1023 - 52;
    }
    format_decimal_parts(out, negative, mantissa, exponent2, conv, flags, width, precision_set, precision);
}

static unsigned int hex_frac_nibble(uint64_t mantissa, unsigned int frac_bits, size_t index) {
    int shift = (int) frac_bits - 4 * (int) (index + 1u);

    if (shift >= 0)
        return (unsigned int) ((mantissa >> (unsigned int) shift) & 0xFu);
    {
        unsigned int bits = frac_bits - 4u * (unsigned int) index;
        return (unsigned int) ((mantissa & (((uint64_t) 1u << bits) - 1u)) << (4u - bits));
    }
}

static void format_hex_parts(struct out_buf *out, int negative, uint64_t mantissa, int64_t exponent,
                             unsigned int leading_bit, unsigned int frac_bits, int uppercase, unsigned int flags,
                             size_t width, int precision_set, size_t precision) {
    const char  *hexdigits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    unsigned int hex_digits = (frac_bits + 3u) / 4u;
    size_t       p;
    size_t       i;
    size_t       sign_len;
    char         sign = 0;
    int          has_point;
    int          hex_carry = 0;
    size_t       total;
    size_t       pad;
    size_t       exp_len;
    char         leading;

    if (precision_set) {
        p = precision;
        if (p < (size_t) hex_digits) {
            unsigned int last_bit = (unsigned int) (leading_bit - 4u * (unsigned int) p);
            uint64_t     mask = (1ULL << last_bit) - 1u;
            uint64_t     dropped = mantissa & mask;
            uint64_t     half = 1ULL << (last_bit - 1u);
            if (dropped > half || (dropped == half && ((mantissa >> last_bit) & 1u) != 0u)) {
                uint64_t add = 1ULL << last_bit;
                if (mantissa > (uint64_t) -1 - add) {
                    mantissa = 0;
                    hex_carry = 1;
                } else {
                    mantissa += add;
                }
            }
        }
    } else {
        p = 0;
        if (mantissa != 0) {
            for (i = hex_digits; i > 0; i--) {
                if (hex_frac_nibble(mantissa, frac_bits, i - 1u) != 0) {
                    p = i;
                    break;
                }
            }
        }
    }

    if (negative)
        sign = '-';
    else if ((flags & FMT_PLUS) != 0)
        sign = '+';
    else if ((flags & FMT_SPACE) != 0)
        sign = ' ';

    sign_len = sign != 0 ? 1u : 0u;
    has_point = p > 0 || (flags & FMT_ALT) != 0;
    exp_len = exponent_length(exponent, 1);
    total = add_saturating(0, sign_len);
    total = add_saturating(total, 2u);
    total = add_saturating(total, 1u);
    total = add_saturating(total, has_point ? 1u : 0u);
    total = add_saturating(total, p);
    total = add_saturating(total, exp_len);
    pad = width > total ? width - total : 0;

    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) == 0)
        out_repeat(out, ' ', pad);
    if (sign != 0)
        out_putc(out, sign);
    out_write(out, uppercase ? "0X" : "0x", 2);
    if ((flags & FMT_LEFT) == 0 && (flags & FMT_ZERO) != 0)
        out_repeat(out, '0', pad);
    if (hex_carry)
        leading = '2';
    else
        leading = hexdigits[(unsigned int) ((mantissa >> leading_bit) & 0xFu)];
    out_putc(out, leading);
    if (has_point)
        out_putc(out, '.');
    if (p > 0) {
        size_t actual = p < (size_t) hex_digits ? p : (size_t) hex_digits;
        for (i = 0; i < actual; i++)
            out_putc(out, hexdigits[hex_frac_nibble(mantissa, frac_bits, i)]);
        if (p > (size_t) hex_digits)
            out_repeat(out, '0', p - (size_t) hex_digits);
    }
    write_float_exponent(out, uppercase ? 'P' : 'p', exponent, 1);
    if ((flags & FMT_LEFT) != 0)
        out_repeat(out, ' ', pad);
}

static void format_hex_float(struct out_buf *out, double value, int uppercase, unsigned int flags, size_t width,
                             int precision_set, size_t precision) {
    uint64_t     bits = double_to_bits(value);
    int          negative = (int) (bits >> 63);
    unsigned int exponent_bits = (unsigned int) ((bits >> 52) & 0x7ffu);
    uint64_t     fraction = bits & ((1ULL << 52) - 1u);
    uint64_t     mantissa = 0;
    int64_t      exponent = 0;

    if (exponent_bits == 0x7ffu) {
        format_float_special(out, negative, uppercase, fraction != 0, flags, width);
        return;
    }
    if (exponent_bits == 0) {
        if (fraction != 0) {
            mantissa = fraction;
            exponent = -1022;
        }
    } else {
        mantissa = (1ULL << 52) | fraction;
        exponent = (int64_t) exponent_bits - 1023;
    }
    format_hex_parts(out, negative, mantissa, exponent, 52u, 52u, uppercase, flags, width, precision_set, precision);
}

#if LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384
static void long_double_parts(long double value, int *negative, int *is_nan, int *is_inf, uint64_t *mantissa,
                              int *exponent2) {
    const unsigned char *bytes = (const unsigned char *) &value;
    uint64_t             significand = 0;
    unsigned int         exponent_word;
    int                  i;

    for (i = 0; i < 8; i++)
        significand |= (uint64_t) bytes[i] << (8 * i);
    exponent_word = (unsigned int) bytes[8] | ((unsigned int) bytes[9] << 8);
    *negative = (int) ((exponent_word >> 15) & 1u);
    exponent_word &= 0x7fffu;
    *is_nan = 0;
    *is_inf = 0;
    *mantissa = 0;
    *exponent2 = 0;
    if (exponent_word == 0x7fffu) {
        if ((significand & 0x7fffffffffffffffULL) != 0)
            *is_nan = 1;
        else
            *is_inf = 1;
        return;
    }
    *mantissa = significand;
    if (exponent_word == 0)
        *exponent2 = -16445;
    else
        *exponent2 = (int) exponent_word - 16383 - 63;
}
#else
static void long_double_parts(long double value, int *negative, int *is_nan, int *is_inf, uint64_t *mantissa,
                              int *exponent2) {
    double       converted = (double) value;
    uint64_t     bits = double_to_bits(converted);
    unsigned int exponent_bits = (unsigned int) ((bits >> 52) & 0x7ffu);
    uint64_t     fraction = bits & ((1ULL << 52) - 1u);

    *negative = (int) (bits >> 63);
    *is_nan = 0;
    *is_inf = 0;
    *mantissa = 0;
    *exponent2 = 0;
    if (exponent_bits == 0x7ffu) {
        if (fraction != 0)
            *is_nan = 1;
        else
            *is_inf = 1;
        return;
    }
    if (exponent_bits == 0) {
        *mantissa = fraction;
        *exponent2 = -1074;
    } else {
        *mantissa = (1ULL << 52) | fraction;
        *exponent2 = (int) exponent_bits - 1023 - 52;
    }
}
#endif

static void format_long_double_decimal(struct out_buf *out, long double value, char conv, unsigned int flags,
                                       size_t width, int precision_set, size_t precision) {
    int      negative;
    int      is_nan;
    int      is_inf;
    int      uppercase = conv == 'F' || conv == 'E' || conv == 'G';
    uint64_t mantissa;
    int      exponent2;

    long_double_parts(value, &negative, &is_nan, &is_inf, &mantissa, &exponent2);
    if (is_nan || is_inf) {
        format_float_special(out, negative, uppercase, is_nan, flags, width);
        return;
    }
    format_decimal_parts(out, negative, mantissa, exponent2, conv, flags, width, precision_set, precision);
}

static void format_long_double_hex(struct out_buf *out, long double value, int uppercase, unsigned int flags,
                                   size_t width, int precision_set, size_t precision) {
#if LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384
    int      negative;
    int      is_nan;
    int      is_inf;
    uint64_t mantissa;
    int      exponent2;
    int64_t  exponent = 0;

    long_double_parts(value, &negative, &is_nan, &is_inf, &mantissa, &exponent2);
    if (is_nan || is_inf) {
        format_float_special(out, negative, uppercase, is_nan, flags, width);
        return;
    }
    if (mantissa != 0) {
        int highest = 63;
        int shift;
        while (highest > 0 && (mantissa & (1ULL << highest)) == 0)
            highest--;
        shift = 63 - highest;
        if (shift > 0) {
            mantissa <<= shift;
            exponent2 -= shift;
        }
        exponent = (int64_t) exponent2 + 63;
    }
    format_hex_parts(out, negative, mantissa, exponent, 63u, 63u, uppercase, flags, width, precision_set, precision);
#else
    format_hex_float(out, (double) value, uppercase, flags, width, precision_set, precision);
#endif
}

static int format_core(struct out_buf *out, const char *fmt, va_list *args) {
    const char *p = fmt;

    while (*p != '\0') {
        unsigned int flags = 0;
        size_t       width = 0;
        int          precision_set = 0;
        size_t       precision = 0;
        int          length = LEN_NONE;
        char         conv;

        if (*p != '%') {
            const char *start = p;
            while (*p != '\0' && *p != '%')
                p++;
            out_write(out, start, (size_t) (p - start));
            continue;
        }

        p++;
        if (*p == '%') {
            out_putc(out, '%');
            p++;
            continue;
        }

        while (*p != '\0') {
            if (*p == '-')
                flags |= FMT_LEFT;
            else if (*p == '+')
                flags |= FMT_PLUS;
            else if (*p == ' ')
                flags |= FMT_SPACE;
            else if (*p == '#')
                flags |= FMT_ALT;
            else if (*p == '0')
                flags |= FMT_ZERO;
            else if (*p == '\'') {
                /* Grouping is accepted for compatibility and ignored. */
            } else {
                break;
            }
            p++;
        }

        if (*p == '*') {
            int value = va_arg(*args, int);
            p++;
            if (value < 0) {
                flags |= FMT_LEFT;
                width = (size_t) (-(value + 1)) + 1u;
            } else {
                width = (size_t) value;
            }
        } else if (*p >= '0' && *p <= '9') {
            width = parse_decimal(&p);
        }

        if (*p == '.') {
            p++;
            precision_set = 1;
            if (*p == '*') {
                int value = va_arg(*args, int);
                p++;
                if (value < 0) {
                    precision_set = 0;
                } else {
                    precision = (size_t) value;
                }
            } else {
                precision = parse_decimal(&p);
            }
        }

        if (*p == 'h') {
            p++;
            if (*p == 'h') {
                p++;
                length = LEN_HH;
            } else {
                length = LEN_H;
            }
        } else if (*p == 'l') {
            p++;
            if (*p == 'l') {
                p++;
                length = LEN_LL;
            } else {
                length = LEN_L;
            }
        } else if (*p == 'j') {
            p++;
            length = LEN_J;
        } else if (*p == 'z') {
            p++;
            length = LEN_Z;
        } else if (*p == 't') {
            p++;
            length = LEN_T;
        } else if (*p == 'L') {
            p++;
            length = LEN_BIG_L;
        }

        conv = *p;
        if (conv == '\0')
            break;
        p++;

        switch (conv) {
            case 'd':
            case 'i': {
                intmax_t  signed_value;
                uintmax_t magnitude;
                int       negative;

                switch (length) {
                    case LEN_HH:
                        signed_value = (intmax_t) (int) (signed char) va_arg(*args, int);
                        break;
                    case LEN_H:
                        signed_value = (short) va_arg(*args, int);
                        break;
                    case LEN_L: {
                        long value = va_arg(*args, long);
                        signed_value = (intmax_t) value;
                        break;
                    }
                    case LEN_LL: {
                        long long value = va_arg(*args, long long);
                        signed_value = (intmax_t) value;
                        break;
                    }
                    case LEN_J:
                        signed_value = va_arg(*args, intmax_t);
                        break;
                    case LEN_Z:
                    case LEN_T: {
                        ptrdiff_t value = va_arg(*args, ptrdiff_t);
                        signed_value = (intmax_t) value;
                        break;
                    }
                    default: {
                        int value = va_arg(*args, int);
                        signed_value = (intmax_t) value;
                        break;
                    }
                }

                if (signed_value < 0) {
                    negative = 1;
                    magnitude = (uintmax_t) (-(signed_value + 1)) + 1u;
                } else {
                    negative = 0;
                    magnitude = (uintmax_t) signed_value;
                }
                format_number(out, magnitude, negative, 10, 0, flags, width, precision_set, precision);
                break;
            }
            case 'u':
            case 'o':
            case 'x':
            case 'X':
            case 'b':
            case 'B': {
                uintmax_t    unsigned_value;
                unsigned int base = 10;
                int          uppercase = 0;

                switch (length) {
                    case LEN_HH:
                        unsigned_value = (unsigned char) va_arg(*args, int);
                        break;
                    case LEN_H:
                        unsigned_value = (unsigned short) va_arg(*args, int);
                        break;
                    case LEN_L: {
                        unsigned long value = va_arg(*args, unsigned long);
                        unsigned_value = (uintmax_t) value;
                        break;
                    }
                    case LEN_LL: {
                        unsigned long long value = va_arg(*args, unsigned long long);
                        unsigned_value = (uintmax_t) value;
                        break;
                    }
                    case LEN_J:
                        unsigned_value = va_arg(*args, uintmax_t);
                        break;
                    case LEN_Z: {
                        size_t value = va_arg(*args, size_t);
                        unsigned_value = (uintmax_t) value;
                        break;
                    }
                    case LEN_T: {
                        size_t value = va_arg(*args, size_t);
                        unsigned_value = (uintmax_t) value;
                        break;
                    }
                    default: {
                        unsigned int value = va_arg(*args, unsigned int);
                        unsigned_value = (uintmax_t) value;
                        break;
                    }
                }

                if (conv == 'o')
                    base = 8;
                else if (conv == 'x' || conv == 'X') {
                    base = 16;
                    uppercase = conv == 'X';
                } else if (conv == 'b' || conv == 'B') {
                    base = 2;
                    uppercase = conv == 'B';
                }
                flags &= ~(FMT_PLUS | FMT_SPACE);
                format_number(out, unsigned_value, 0, base, uppercase, flags, width, precision_set, precision);
                break;
            }
            case 'f':
            case 'F':
            case 'e':
            case 'E':
            case 'g':
            case 'G':
            case 'a':
            case 'A': {
                if (conv == 'a' || conv == 'A') {
                    if (length == LEN_BIG_L)
                        format_long_double_hex(out, va_arg(*args, long double), conv == 'A', flags, width,
                                               precision_set, precision);
                    else
                        format_hex_float(out, va_arg(*args, double), conv == 'A', flags, width, precision_set,
                                         precision);
                } else {
                    if (length == LEN_BIG_L)
                        format_long_double_decimal(out, va_arg(*args, long double), conv, flags, width, precision_set,
                                                   precision);
                    else
                        format_float_decimal(out, va_arg(*args, double), conv, flags, width, precision_set, precision);
                }
                break;
            }
            case 'c': {
                if (length == LEN_L) {
                    unsigned int wint_value = va_arg(*args, unsigned int);
                    char         encoded[4];
                    size_t       encoded_len;

                    encoded_len = utf8_encode_codepoint((uint32_t) wint_value, encoded);
                    format_text(out, encoded, encoded_len, flags & FMT_LEFT, width);
                } else {
                    unsigned char value = (unsigned char) va_arg(*args, int);

                    format_text(out, (const char *) &value, 1, flags & FMT_LEFT, width);
                }
                break;
            }
            case 's': {
                if (length == LEN_L) {
                    const seider_wchar_t *wide = va_arg(*args, const seider_wchar_t *);

                    if (wide == NULL) {
                        size_t len = 6;

                        if (precision_set && precision < len)
                            len = precision;
                        format_text(out, "(null)", len, flags & FMT_LEFT, width);
                    } else {
                        format_wide_string(out, wide, flags, width, precision_set, precision);
                    }
                } else {
                    char       *arg = va_arg(*args, char *);
                    const char *text = arg != NULL ? arg : "(null)";
                    size_t      len = 0;

                    if (precision_set) {
                        while (len < precision && text[len] != '\0')
                            len++;
                    } else {
                        while (text[len] != '\0')
                            len++;
                    }
                    format_text(out, text, len, flags & FMT_LEFT, width);
                }
                break;
            }
            case 'p': {
                void *pointer = va_arg(*args, void *);

                if (pointer == NULL) {
                    format_text(out, "(nil)", 5, flags & FMT_LEFT, width);
                } else {
                    uintptr_t    address = (uintptr_t) pointer;
                    unsigned int pointer_flags = (flags & ~(FMT_PLUS | FMT_SPACE)) | FMT_ALT;
                    format_number(out, (uintmax_t) address, 0, 16, 0, pointer_flags, width, precision_set, precision);
                }
                break;
            }
            case 'n': {
                size_t count = out->pos;

                switch (length) {
                    case LEN_HH: {
                        signed char *dest = va_arg(*args, signed char *);

                        if (dest != NULL)
                            *dest = (signed char) count;
                        break;
                    }
                    case LEN_H: {
                        short *dest = va_arg(*args, short *);

                        if (dest != NULL)
                            *dest = (short) count;
                        break;
                    }
                    case LEN_L: {
                        long *dest = va_arg(*args, long *);

                        if (dest != NULL)
                            *dest = (long) count;
                        break;
                    }
                    case LEN_LL: {
                        long long *dest = va_arg(*args, long long *);

                        if (dest != NULL)
                            *dest = (long long) count;
                        break;
                    }
                    case LEN_J: {
                        intmax_t *dest = va_arg(*args, intmax_t *);

                        if (dest != NULL)
                            *dest = (intmax_t) count;
                        break;
                    }
                    case LEN_Z:
                    case LEN_T: {
                        ptrdiff_t *dest = va_arg(*args, ptrdiff_t *);

                        if (dest != NULL)
                            *dest = (ptrdiff_t) count;
                        break;
                    }
                    default: {
                        int *dest = va_arg(*args, int *);

                        if (dest != NULL)
                            *dest = (int) count;
                        break;
                    }
                }
                break;
            }
            case '%':
                out_putc(out, '%');
                break;
            default:
                return out_finish(out);
        }
    }

    return out_finish(out);
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list args) {
    struct out_buf out;
    va_list        copy;
    int            result;

    out.buf = buf;
    out.cap = (buf != NULL && size > 0) ? size : 0;
    out.pos = 0;
    out.overflow = 0;

    if (fmt == NULL) {
        if (out.cap > 0)
            out.buf[0] = '\0';
        return -1;
    }
    va_copy(copy, args);
    result = format_core(&out, fmt, &copy);
    va_end(copy);
    return result;
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list args;
    int     result;

    va_start(args, fmt);
    result = vsnprintf(buf, size, fmt, args);
    va_end(args);
    return result;
}

int vscnprintf(char *buf, size_t size, const char *fmt, va_list args) {
    int result;

    if (size == 0 || buf == NULL)
        return 0;
    result = vsnprintf(buf, size, fmt, args);
    if (result < 0)
        return result;
    if ((size_t) result >= size)
        return (int) (size - 1);
    return result;
}

int scnprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list args;
    int     result;

    va_start(args, fmt);
    result = vscnprintf(buf, size, fmt, args);
    va_end(args);
    return result;
}

int vsprintf(char *buf, const char *fmt, va_list args) {
    struct out_buf out;
    va_list        copy;
    int            result;

    out.buf = buf;
    out.cap = buf != NULL ? (size_t) -1 : 0;
    out.pos = 0;
    out.overflow = 0;

    if (fmt == NULL) {
        if (out.buf != NULL)
            out.buf[0] = '\0';
        return -1;
    }
    va_copy(copy, args);
    result = format_core(&out, fmt, &copy);
    va_end(copy);
    return result;
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list args;
    int     result;

    va_start(args, fmt);
    result = vsprintf(buf, fmt, args);
    va_end(args);
    return result;
}

static int is_space_char(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }

static int is_digit_char(char c) { return c >= '0' && c <= '9'; }

static size_t utf8_decode_codepoint(const char *text, uint32_t *codepoint) {
    const unsigned char *bytes = (const unsigned char *) text;
    unsigned char        first = bytes[0];
    uint32_t             value;
    size_t               length;
    size_t               i;

    if (first < 0x80u) {
        *codepoint = first;
        return 1;
    }
    if ((first & 0xE0u) == 0xC0u) {
        value = first & 0x1Fu;
        length = 2;
    } else if ((first & 0xF0u) == 0xE0u) {
        value = first & 0x0Fu;
        length = 3;
    } else if ((first & 0xF8u) == 0xF0u) {
        value = first & 0x07u;
        length = 4;
    } else {
        *codepoint = first;
        return 1;
    }
    for (i = 1; i < length; i++) {
        if ((bytes[i] & 0xC0u) != 0x80u) {
            *codepoint = first;
            return 1;
        }
        value = (value << 6) | (bytes[i] & 0x3Fu);
    }
    if ((length == 2 && value < 0x80u) || (length == 3 && value < 0x800u) || (length == 4 && value < 0x10000u) ||
        value > 0x10FFFFu || (value >= 0xD800u && value <= 0xDFFFu)) {
        *codepoint = first;
        return 1;
    }
    *codepoint = value;
    return length;
}

static int is_wide_space(uint32_t codepoint) {
    return codepoint == 0x20u || codepoint == 0x09u || codepoint == 0x0Au || codepoint == 0x0Bu || codepoint == 0x0Cu ||
           codepoint == 0x0Du;
}

static size_t store_wide_codepoint(seider_wchar_t *dest, uint32_t codepoint, int write_value) {
    if (sizeof(seider_wchar_t) == 2 && codepoint > 0xFFFFu && codepoint <= 0x10FFFFu) {
        uint32_t high = 0xD800u + ((codepoint - 0x10000u) >> 10);
        uint32_t low = 0xDC00u + (codepoint & 0x3FFu);

        if (write_value && dest != NULL) {
            dest[0] = (seider_wchar_t) high;
            dest[1] = (seider_wchar_t) low;
        }
        return 2;
    }
    if (write_value && dest != NULL)
        dest[0] = (seider_wchar_t) codepoint;
    return 1;
}

static int digit_value(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static int parse_scanset(const char **cursor, unsigned char *set, int *inverted_out) {
    const char *p = *cursor;
    int         invert = 0;
    int         i;

    for (i = 0; i < 256; i++)
        set[i] = 0;
    if (*p == '^') {
        invert = 1;
        p++;
    }
    if (*p == ']' || *p == '-') {
        set[(unsigned char) *p] = 1;
        p++;
    }
    while (*p != '\0' && *p != ']') {
        unsigned char start = (unsigned char) *p;
        if (p[1] == '-' && p[2] != '\0' && p[2] != ']') {
            unsigned char end = (unsigned char) p[2];
            if (start <= end) {
                for (i = (int) start; i <= (int) end; i++)
                    set[i] = 1;
            } else {
                set[start] = 1;
                set[end] = 1;
            }
            p += 3;
        } else {
            set[start] = 1;
            p++;
        }
    }
    if (*p != ']')
        return 0;
    p++;
    if (invert) {
        for (i = 0; i < 256; i++)
            set[i] = (unsigned char) (set[i] == 0);
    }
    set[0] = 0;
    *cursor = p;
    if (inverted_out != NULL)
        *inverted_out = invert;
    return 1;
}

static void store_integer(va_list *args, int length, int is_signed, uintmax_t value) {
    if (is_signed) {
        switch (length) {
            case LEN_HH: {
                signed char *dest = va_arg(*args, signed char *);

                if (dest != NULL)
                    *dest = (signed char) value;
                break;
            }
            case LEN_H: {
                short *dest = va_arg(*args, short *);

                if (dest != NULL)
                    *dest = (short) value;
                break;
            }
            case LEN_L: {
                long *dest = va_arg(*args, long *);

                if (dest != NULL)
                    *dest = (long) value;
                break;
            }
            case LEN_LL: {
                long long *dest = va_arg(*args, long long *);

                if (dest != NULL)
                    *dest = (long long) value;
                break;
            }
            case LEN_J: {
                intmax_t *dest = va_arg(*args, intmax_t *);

                if (dest != NULL)
                    *dest = (intmax_t) value;
                break;
            }
            case LEN_Z:
            case LEN_T: {
                ptrdiff_t *dest = va_arg(*args, ptrdiff_t *);

                if (dest != NULL)
                    *dest = (ptrdiff_t) value;
                break;
            }
            default: {
                int *dest = va_arg(*args, int *);

                if (dest != NULL)
                    *dest = (int) value;
                break;
            }
        }
    } else {
        switch (length) {
            case LEN_HH: {
                unsigned char *dest = va_arg(*args, unsigned char *);

                if (dest != NULL)
                    *dest = (unsigned char) value;
                break;
            }
            case LEN_H: {
                unsigned short *dest = va_arg(*args, unsigned short *);

                if (dest != NULL)
                    *dest = (unsigned short) value;
                break;
            }
            case LEN_L: {
                unsigned long *dest = va_arg(*args, unsigned long *);

                if (dest != NULL)
                    *dest = (unsigned long) value;
                break;
            }
            case LEN_LL: {
                unsigned long long *dest = va_arg(*args, unsigned long long *);

                if (dest != NULL)
                    *dest = (unsigned long long) value;
                break;
            }
            case LEN_J: {
                uintmax_t *dest = va_arg(*args, uintmax_t *);

                if (dest != NULL)
                    *dest = value;
                break;
            }
            case LEN_Z:
            case LEN_T: {
                size_t *dest = va_arg(*args, size_t *);

                if (dest != NULL)
                    *dest = (size_t) value;
                break;
            }
            default: {
                unsigned int *dest = va_arg(*args, unsigned int *);

                if (dest != NULL)
                    *dest = (unsigned int) value;
                break;
            }
        }
    }
}

static int has_room(size_t used, size_t width, int width_set) { return !width_set || used < width; }

static void dd_two_sum(double a, double b, double *sum, double *error) {
    double s = a + b;
    double b_virtual = s - a;
    double err = (a - (s - b_virtual)) + (b - b_virtual);

    *sum = s;
    *error = err;
}

static double scale_power_of_two(int exponent);

static int double_is_finite(double value) {
    return (double_to_bits(value) & 0x7ff0000000000000ULL) != 0x7ff0000000000000ULL;
}

static void dd_two_prod(double a, double b, double *prod, double *error) {
    double p = a * b;
    double split_a = 134217729.0 * a;
    double a_high = split_a - (split_a - a);
    double a_low = a - a_high;
    double split_b = 134217729.0 * b;
    double b_high = split_b - (split_b - b);
    double b_low = b - b_high;
    double err = ((a_high * b_high - p) + a_high * b_low + a_low * b_high) + a_low * b_low;

    *prod = p;
    *error = err;
}

static void dd_add(double a_high, double a_low, double b_high, double b_low, double *sum_high, double *sum_low) {
    double s;
    double e;
    double t;
    double f;

    dd_two_sum(a_high, b_high, &s, &e);
    e += a_low + b_low;
    dd_two_sum(s, e, &t, &f);
    *sum_high = t;
    *sum_low = f;
}

static void dd_mul(double a_high, double a_low, double b_high, double b_low, double *product_high,
                   double *product_low) {
    double p;
    double e;
    double err;
    int    exp_a;
    int    exp_b;
    int    shift;

    if (a_high == 0.0 || b_high == 0.0) {
        *product_high = 0.0;
        *product_low = 0.0;
        return;
    }
    if (!double_is_finite(a_high) || !double_is_finite(b_high)) {
        *product_high = a_high * b_high;
        *product_low = 0.0;
        return;
    }

    /* Balance operand magnitudes before Dekker splitting so that neither the
     * split constant nor the error product overflows near DBL_MAX. */
    exp_a = (int) ((double_to_bits(a_high) >> 52) & 0x7ffu) - 1023;
    exp_b = (int) ((double_to_bits(b_high) >> 52) & 0x7ffu) - 1023;
    shift = (exp_a + exp_b) / 2 - exp_a;
    if (shift != 0) {
        double scale_a = scale_power_of_two(shift);
        double scale_b = scale_power_of_two(-shift);

        a_high *= scale_a;
        a_low *= scale_a;
        b_high *= scale_b;
        b_low *= scale_b;
    }

    dd_two_prod(a_high, b_high, &p, &e);
    if (!double_is_finite(p)) {
        *product_high = p;
        *product_low = 0.0;
        return;
    }
    err = a_high * b_low + a_low * b_high + a_low * b_low;
    dd_two_sum(p, e + err, product_high, product_low);
    if (!double_is_finite(*product_high)) {
        *product_high = p;
        *product_low = 0.0;
    }
}

static void dd_power_of_ten(unsigned int exponent, int negative, double *high, double *low) {
    double result_high = 1.0;
    double result_low = 0.0;
    double base_high;
    double base_low;

    if (!negative) {
        base_high = 10.0;
        base_low = 0.0;
    } else {
        double product;
        double error;

        base_high = 0.1;
        dd_two_prod(base_high, 10.0, &product, &error);
        base_low = ((1.0 - product) - error) / 10.0;
    }

    while (exponent != 0u) {
        if ((exponent & 1u) != 0u)
            dd_mul(result_high, result_low, base_high, base_low, &result_high, &result_low);
        exponent >>= 1;
        if (exponent != 0u)
            dd_mul(base_high, base_low, base_high, base_low, &base_high, &base_low);
    }
    *high = result_high;
    *low = result_low;
}

static double dd_to_double(double high, double low) { return high + low; }

static double dd_to_double_scaled(double high, double low) {
#if LDBL_MANT_DIG > DBL_MANT_DIG
    return (double) (((long double) high + (long double) low) * 0x1p-128L);
#else
    return (high * 0x1p-128) + (low * 0x1p-128);
#endif
}

static double apply_decimal_scale(double value_high, double value_low, int exponent) {
    double power_high;
    double power_low;
    double product_high;
    double product_low;

    if (value_high == 0.0 && value_low == 0.0)
        return 0.0;
    if (exponent > 308)
        return make_infinity();
    if (exponent < -400)
        return 0.0;

    if (exponent > 300) {
        dd_power_of_ten(300u, 0, &power_high, &power_low);
        dd_mul(value_high, value_low, power_high, power_low, &product_high, &product_low);
        if (!double_is_finite(product_high))
            return make_infinity();
        value_high = product_high;
        value_low = product_low;
        exponent -= 300;
    } else if (exponent < -300) {
        int remainder = exponent + 300;
        dd_power_of_ten((unsigned int) (-remainder), 1, &power_high, &power_low);
        dd_mul(value_high, value_low, power_high, power_low, &product_high, &product_low);
        value_high = product_high;
        value_low = product_low;
        exponent = -300;
    }

    if (exponent >= 0) {
        dd_power_of_ten((unsigned int) exponent, 0, &power_high, &power_low);
    } else {
        dd_power_of_ten((unsigned int) (-exponent), 1, &power_high, &power_low);
    }
    if (exponent < -260) {
        power_high *= 0x1p128;
        power_low *= 0x1p128;
        dd_mul(value_high, value_low, power_high, power_low, &product_high, &product_low);
        if (!double_is_finite(product_high))
            return make_infinity();
        {
            int exponent_bits = (int) ((double_to_bits(product_high) >> 52) & 0x7ffu) - 1023 - 128;

            if (exponent_bits >= -1022)
                return dd_to_double(product_high, product_low) * 0x1p-128;
        }
        return dd_to_double_scaled(product_high, product_low);
    }
    dd_mul(value_high, value_low, power_high, power_low, &product_high, &product_low);
    if (!double_is_finite(product_high))
        return make_infinity();
    return dd_to_double(product_high, product_low);
}

static double scale_power_of_two(int exponent) {
    double       result = 1.0;
    double       base;
    unsigned int power;

    if (exponent >= 0) {
        base = 2.0;
        power = (unsigned int) exponent;
    } else {
        base = 0.5;
        power = (unsigned int) (-(exponent + 1)) + 1u;
    }
    while (power != 0) {
        if ((power & 1u) != 0u)
            result *= base;
        power >>= 1;
        if (power != 0)
            base *= base;
    }
    return result;
}

static double apply_binary_scale(double value, int exponent) {
    double result = value;

    while (exponent > 1000) {
        result *= 0x1p1000;
        exponent -= 1000;
    }
    while (exponent < -1000) {
        result *= 0x1p-1000;
        exponent += 1000;
    }
    return result * scale_power_of_two(exponent);
}

static long double scale_power_of_two_ld(int exponent) {
    long double  result = 1.0L;
    long double  base;
    unsigned int power;

    if (exponent >= 0) {
        base = 2.0L;
        power = (unsigned int) exponent;
    } else {
        base = 0.5L;
        power = (unsigned int) (-(exponent + 1)) + 1u;
    }
    while (power != 0) {
        if ((power & 1u) != 0u)
            result *= base;
        power >>= 1;
        if (power != 0)
            base *= base;
    }
    return result;
}

static long double apply_binary_scale_ld(long double value, int exponent) {
    long double result = value;

    while (exponent > 1000) {
        result *= 0x1p1000L;
        exponent -= 1000;
    }
    while (exponent < -1000) {
        result *= 0x1p-1000L;
        exponent += 1000;
    }
    return result * scale_power_of_two_ld(exponent);
}

static void dd_scaled_mul(double a_high, double a_low, int a_exp, double b_high, double b_low, int b_exp,
                          double *result_high, double *result_low, int *result_exp) {
    double product_high;
    double product_low;
    int    exponent = a_exp + b_exp;

    dd_mul(a_high, a_low, b_high, b_low, &product_high, &product_low);
    if (product_high >= 2.0) {
        product_high *= 0.5;
        product_low *= 0.5;
        exponent++;
    } else if (product_high > 0.0 && product_high < 1.0) {
        product_high *= 2.0;
        product_low *= 2.0;
        exponent--;
    }
    *result_high = product_high;
    *result_low = product_low;
    *result_exp = exponent;
}

static void dd_power_of_ten_scaled(unsigned int exponent, int negative, double *result_high, double *result_low,
                                   int *result_exp) {
    double result_h = 1.0;
    double result_l = 0.0;
    int    result_e = 0;
    double base_h;
    double base_l;
    int    base_e = 0;
    double product_h;
    double product_l;
    int    product_e;

    if (!negative) {
        base_h = 10.0;
        base_l = 0.0;
    } else {
        double product;
        double error;

        base_h = 0.1;
        dd_two_prod(base_h, 10.0, &product, &error);
        base_l = ((1.0 - product) - error) / 10.0;
    }
    while (base_h >= 2.0) {
        base_h *= 0.5;
        base_l *= 0.5;
        base_e++;
    }
    while (base_h < 1.0) {
        base_h *= 2.0;
        base_l *= 2.0;
        base_e--;
    }

    while (exponent != 0u) {
        if ((exponent & 1u) != 0u) {
            dd_scaled_mul(result_h, result_l, result_e, base_h, base_l, base_e, &product_h, &product_l, &product_e);
            result_h = product_h;
            result_l = product_l;
            result_e = product_e;
        }
        exponent >>= 1;
        if (exponent != 0u) {
            dd_scaled_mul(base_h, base_l, base_e, base_h, base_l, base_e, &product_h, &product_l, &product_e);
            base_h = product_h;
            base_l = product_l;
            base_e = product_e;
        }
    }
    *result_high = result_h;
    *result_low = result_l;
    *result_exp = result_e;
}

static long double decimal_to_long_double(double sig_high, double sig_low, int decimal_exponent) {
    double      power_high;
    double      power_low;
    int         power_exp;
    double      product_high;
    double      product_low;
    long double result;

    if ((sig_high == 0.0 && sig_low == 0.0) || decimal_exponent < -5000)
        return 0.0L;
    if (decimal_exponent > 5000)
        return (long double) make_infinity();
    dd_power_of_ten_scaled((unsigned int) (decimal_exponent < 0 ? -decimal_exponent : decimal_exponent),
                           decimal_exponent < 0, &power_high, &power_low, &power_exp);
    dd_mul(sig_high, sig_low, power_high, power_low, &product_high, &product_low);
    result = (long double) product_high + (long double) product_low;
    return apply_binary_scale_ld(result, power_exp);
}

static double hex_to_double(uint64_t significand, int64_t exponent2, int discard_first, int discard_tail_nonzero,
                            int discard_any_nonzero, int negative) {
    uint64_t temp = significand;
    int      bits = 0;
    int64_t  final_exponent;
    int64_t  value_exponent;
    double   value;

    if (significand == 0) {
        value = 0.0;
        return negative ? -value : value;
    }
    while (temp != 0) {
        bits++;
        temp >>= 1;
    }
    value_exponent = exponent2 + bits - 1;
    if (value_exponent < -1022) {
        uint64_t sign_bits = negative ? 0x8000000000000000ULL : 0ULL;
        int64_t  units_exponent = exponent2 + 1074;
        uint64_t units;

        if (units_exponent >= 0) {
            units = significand << (unsigned int) units_exponent;
        } else {
            int64_t shift64 = -units_exponent;

            if (shift64 > 64)
                return bits_to_double(sign_bits);
            if (shift64 == 64) {
                uint64_t half = 1ULL << 63;
                int      round_up;

                round_up = significand > half || (significand == half && discard_any_nonzero);
                units = round_up ? 1u : 0u;
            } else {
                int      shift = (int) shift64;
                uint64_t mask = (1ULL << shift) - 1u;
                uint64_t dropped = significand & mask;
                uint64_t half = 1ULL << (shift - 1);
                int      round_up = 0;

                units = significand >> shift;
                if (dropped > half || (dropped == half && (discard_any_nonzero || (units & 1u) != 0u)))
                    round_up = 1;
                if (round_up)
                    units++;
            }
        }
        if (units > (1ULL << 52))
            units = 1ULL << 52;
        return bits_to_double(sign_bits | units);
    }
    if (bits <= 53) {
        if (discard_first > 0 && (discard_tail_nonzero || (significand & 1u) != 0u))
            significand++;
        final_exponent = exponent2;
    } else {
        int      shift = bits - 53;
        uint64_t mask = (1ULL << shift) - 1u;
        uint64_t dropped = significand & mask;
        uint64_t half = 1ULL << (shift - 1);
        int      round_up = 0;

        significand >>= shift;
        if (dropped > half || (dropped == half && (discard_any_nonzero || (significand & 1u) != 0u)))
            round_up = 1;
        if (round_up)
            significand++;
        final_exponent = exponent2 + shift;
    }
    if (final_exponent > 100000)
        final_exponent = 100000;
    else if (final_exponent < -100000)
        final_exponent = -100000;
    value = apply_binary_scale((double) significand, (int) final_exponent);
    return negative ? -value : value;
}

static long double hex_to_long_double(uint64_t significand, int64_t exponent2, int discard_first,
                                      int discard_tail_nonzero, int negative) {
    uint64_t    temp = significand;
    int         bits = 0;
    int64_t     final_exponent = exponent2;
    long double value;

    if (significand == 0) {
        value = 0.0L;
        return negative ? -value : value;
    }
    while (temp != 0) {
        bits++;
        temp >>= 1;
    }
    if (bits < 64) {
        int shift = 64 - bits;

        significand <<= shift;
        final_exponent -= shift;
    } else if (discard_first > 0 && (discard_tail_nonzero || (significand & 1u) != 0u)) {
        if (significand == (uint64_t) -1) {
            significand = 1ULL << 63;
            final_exponent++;
        } else {
            significand++;
        }
    }
    if (final_exponent > 100000)
        final_exponent = 100000;
    else if (final_exponent < -100000)
        final_exponent = -100000;
    value = apply_binary_scale_ld((long double) significand, (int) final_exponent);
    return negative ? -value : value;
}

static void decimal_flush_zeros(double *high, double *low, size_t *digits, int *exponent, int after_dot,
                                size_t pending) {
    while (pending > 0 && *digits < 31u) {
        double product_high;
        double product_low;

        dd_mul(*high, *low, 10.0, 0.0, &product_high, &product_low);
        *high = product_high;
        *low = product_low;
        (*digits)++;
        if (after_dot && *exponent > -100000)
            (*exponent)--;
        pending--;
    }
    if (!after_dot && pending > 0) {
        while (pending > 0 && *exponent < 100000) {
            (*exponent)++;
            pending--;
        }
    }
}

static int parse_float_token(const char **cursor, int width_set, size_t width, double *result, long double *long_result,
                             int want_long_double) {
    const char *p = *cursor;
    size_t      used = 0;
    int         negative = 0;
    double      sig_high = 0.0;
    double      sig_low = 0.0;
    size_t      significand_digits = 0;
    int         decimal_exponent = 0;
    int         seen_digit = 0;
    int         after_dot = 0;
    size_t      pending_zeros = 0;

    if (has_room(used, width, width_set) && (*p == '+' || *p == '-')) {
        if (*p == '-')
            negative = 1;
        p++;
        used++;
    }

    if (*p == 'i' || *p == 'I') {
        static const char word[] = "infinity";
        size_t            matched = 0;

        while (matched < 8u && has_room(used + matched, width, width_set)) {
            char c = p[matched];

            if (c == '\0')
                break;
            if (c >= 'A' && c <= 'Z')
                c = (char) (c - 'A' + 'a');
            if (c != word[matched])
                break;
            matched++;
        }
        if (matched == 8u) {
            p += 8u;
            used += 8u;
            if (want_long_double)
                *long_result = negative ? -(long double) make_infinity() : (long double) make_infinity();
            else
                *result = negative ? -make_infinity() : make_infinity();
            *cursor = p;
            return 1;
        }
        if (matched == 3u) {
            p += 3u;
            used += 3u;
            if (want_long_double)
                *long_result = negative ? -(long double) make_infinity() : (long double) make_infinity();
            else
                *result = negative ? -make_infinity() : make_infinity();
            *cursor = p;
            return 1;
        }
        if (!has_room(used + matched, width, width_set) || p[matched] != '\0')
            return 0;
        return -1;
    }

    if (*p == 'n' || *p == 'N') {
        static const char word[] = "nan";
        size_t            matched = 0;

        while (matched < 3u && has_room(used + matched, width, width_set)) {
            char c = p[matched];

            if (c == '\0')
                break;
            if (c >= 'A' && c <= 'Z')
                c = (char) (c - 'A' + 'a');
            if (c != word[matched])
                break;
            matched++;
        }
        if (matched < 3u) {
            if (!has_room(used + matched, width, width_set) || p[matched] != '\0')
                return 0;
            return -1;
        }
        p += 3u;
        used += 3u;
        if (has_room(used, width, width_set) && *p == '(') {
            size_t scan = 1;
            int    closed = 0;

            while (has_room(used + scan, width, width_set)) {
                char c = p[scan];

                if (c == ')') {
                    closed = 1;
                    break;
                }
                if (c == '\0' || !(is_digit_char(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'))
                    break;
                scan++;
            }
            if (closed) {
                p += scan + 1u;
                used += scan + 1u;
            } else {
                if (!has_room(used + scan, width, width_set) || p[scan] != '\0')
                    return 0;
                return -1;
            }
        }
        if (want_long_double)
            *long_result = negative ? -(long double) make_nan() : (long double) make_nan();
        else
            *result = negative ? -make_nan() : make_nan();
        *cursor = p;
        return 1;
    }

    if (has_room(used, width, width_set) && p[0] == '0' && has_room(used + 1u, width, width_set) &&
        (p[1] == 'x' || p[1] == 'X')) {
        uint64_t significand = 0;
        int64_t  exponent2 = 0;
        int      after_hex_dot = 0;
        int      hex_seen = 0;
        int      discard_first = -1;
        int      discard_tail_nonzero = 0;
        int      discard_any_nonzero = 0;

        p += 2;
        used += 2;
        while (has_room(used, width, width_set) && *p != '\0') {
            int digit;
            int bit_position;

            if (*p == '.') {
                if (after_hex_dot)
                    break;
                after_hex_dot = 1;
                p++;
                used++;
                continue;
            }
            digit = digit_value(*p);
            if (digit < 0 || digit >= 16)
                break;
            hex_seen = 1;
            for (bit_position = 3; bit_position >= 0; bit_position--) {
                int bit = (digit >> bit_position) & 1;

                if (significand == 0 && bit == 0) {
                    if (after_hex_dot && exponent2 > -100000)
                        exponent2--;
                    continue;
                }
                if (significand <= (((uint64_t) -1) >> 1)) {
                    significand = (significand << 1) | (uint64_t) bit;
                    if (after_hex_dot && exponent2 > -100000)
                        exponent2--;
                } else {
                    if (!after_hex_dot && exponent2 < 100000)
                        exponent2++;
                    if (discard_first < 0)
                        discard_first = bit;
                    else if (bit != 0)
                        discard_tail_nonzero = 1;
                    if (bit != 0)
                        discard_any_nonzero = 1;
                }
            }
            p++;
            used++;
        }

        if (!hex_seen) {
            if (*p == '\0')
                return -1;
            return 0;
        }

        if (has_room(used, width, width_set) && (*p == 'p' || *p == 'P')) {
            size_t extra = 1;
            int    exponent_negative = 0;

            if (has_room(used + extra, width, width_set) && (p[extra] == '+' || p[extra] == '-')) {
                exponent_negative = p[extra] == '-';
                extra++;
            }
            if (has_room(used + extra, width, width_set) && is_digit_char(p[extra])) {
                int exponent_value = 0;

                p += extra;
                used += extra;
                while (has_room(used, width, width_set) && is_digit_char(*p)) {
                    if (exponent_value < 100000)
                        exponent_value = exponent_value * 10 + (*p - '0');
                    if (exponent_value > 100000)
                        exponent_value = 100000;
                    p++;
                    used++;
                }
                if (exponent_negative)
                    exponent_value = -exponent_value;
                if (exponent2 > 100000 - exponent_value)
                    exponent2 = 100000;
                else if (exponent2 < -100000 - exponent_value)
                    exponent2 = -100000;
                else
                    exponent2 += exponent_value;
            } else {
                p += extra;
                used += extra;
                if (*p == '\0')
                    return -1;
                return 0;
            }
        }

        if (want_long_double)
            *long_result = hex_to_long_double(significand, exponent2, discard_first, discard_tail_nonzero, negative);
        else
            *result = hex_to_double(significand, exponent2, discard_first, discard_tail_nonzero, discard_any_nonzero,
                                    negative);
        *cursor = p;
        return 1;
    }

    while (has_room(used, width, width_set) && *p != '\0') {
        int digit;
        if (*p == '.') {
            if (after_dot)
                break;
            if (pending_zeros > 0) {
                decimal_flush_zeros(&sig_high, &sig_low, &significand_digits, &decimal_exponent, 0, pending_zeros);
                pending_zeros = 0;
            }
            after_dot = 1;
            p++;
            used++;
            continue;
        }
        if (!is_digit_char(*p))
            break;
        digit = *p - '0';
        seen_digit = 1;
        if (significand_digits == 0 && digit == 0) {
            if (after_dot && decimal_exponent > -100000)
                decimal_exponent--;
        } else if (digit == 0 && significand_digits > 0) {
            if (pending_zeros < 1000000u)
                pending_zeros++;
        } else {
            if (pending_zeros > 0) {
                decimal_flush_zeros(&sig_high, &sig_low, &significand_digits, &decimal_exponent, after_dot,
                                    pending_zeros);
                pending_zeros = 0;
            }
            if (significand_digits < 31u) {
                double product_high;
                double product_low;

                dd_mul(sig_high, sig_low, 10.0, 0.0, &product_high, &product_low);
                dd_add(product_high, product_low, (double) digit, 0.0, &sig_high, &sig_low);
                significand_digits++;
                if (after_dot && decimal_exponent > -100000)
                    decimal_exponent--;
            } else if (!after_dot) {
                if (decimal_exponent < 100000)
                    decimal_exponent++;
            }
        }
        p++;
        used++;
    }
    if (pending_zeros > 0) {
        if (!after_dot)
            decimal_flush_zeros(&sig_high, &sig_low, &significand_digits, &decimal_exponent, 0, pending_zeros);
        pending_zeros = 0;
    }

    if (!seen_digit) {
        if (used > 0 && *p == '\0')
            return -1;
        return 0;
    }

    if (has_room(used, width, width_set) && (*p == 'e' || *p == 'E')) {
        size_t extra = 1;
        int    exponent_negative = 0;

        if (has_room(used + extra, width, width_set) && (p[extra] == '+' || p[extra] == '-')) {
            exponent_negative = p[extra] == '-';
            extra++;
        }
        if (has_room(used + extra, width, width_set) && is_digit_char(p[extra])) {
            int exponent_value = 0;

            p += extra;
            used += extra;
            while (has_room(used, width, width_set) && is_digit_char(*p)) {
                if (exponent_value < 100000)
                    exponent_value = exponent_value * 10 + (*p - '0');
                if (exponent_value > 100000)
                    exponent_value = 100000;
                p++;
                used++;
            }
            if (exponent_negative)
                exponent_value = -exponent_value;
            if (decimal_exponent > 100000 - exponent_value)
                decimal_exponent = 100000;
            else if (decimal_exponent < -100000 - exponent_value)
                decimal_exponent = -100000;
            else
                decimal_exponent += exponent_value;
        } else {
            p += extra;
            used += extra;
            if (*p == '\0')
                return -1;
            return 0;
        }
    }

    if (want_long_double) {
        long double value = decimal_to_long_double(sig_high, sig_low, decimal_exponent);

        *long_result = negative ? -value : value;
    } else {
        double value = apply_decimal_scale(sig_high, sig_low, decimal_exponent);

        *result = negative ? -value : value;
    }
    *cursor = p;
    return 1;
}

static int vsscanf_core(const char *str, const char *fmt, va_list *args) {
    const char *s = str;
    const char *f = fmt;
    int         matches = 0;
    int         input_failure = 0;

    if (str == NULL || fmt == NULL)
        return -1;

    while (*f != '\0') {
        int    suppress = 0;
        size_t width = 0;
        int    width_set = 0;
        int    length = LEN_NONE;
        char   conv;

        if (is_space_char(*f)) {
            while (is_space_char(*f))
                f++;
            while (is_space_char(*s))
                s++;
            continue;
        }

        if (*f != '%') {
            if (*s == '\0') {
                input_failure = 1;
                break;
            }
            if (*s != *f)
                break;
            s++;
            f++;
            continue;
        }

        f++;
        if (*f == '%') {
            if (*s == '\0') {
                input_failure = 1;
                break;
            }
            if (*s != '%')
                break;
            s++;
            f++;
            continue;
        }

        if (*f == '*') {
            suppress = 1;
            f++;
        }

        if (is_digit_char(*f)) {
            width_set = 1;
            width = parse_decimal(&f);
            if (width == 0)
                break;
        }

        if (*f == 'h') {
            f++;
            if (*f == 'h') {
                f++;
                length = LEN_HH;
            } else {
                length = LEN_H;
            }
        } else if (*f == 'l') {
            f++;
            if (*f == 'l') {
                f++;
                length = LEN_LL;
            } else {
                length = LEN_L;
            }
        } else if (*f == 'j') {
            f++;
            length = LEN_J;
        } else if (*f == 'z') {
            f++;
            length = LEN_Z;
        } else if (*f == 't') {
            f++;
            length = LEN_T;
        } else if (*f == 'L') {
            f++;
            length = LEN_BIG_L;
        }

        conv = *f;
        if (conv == '\0')
            break;
        f++;

        if (conv == 'n') {
            if (!suppress) {
                ptrdiff_t count = (ptrdiff_t) (s - str);

                switch (length) {
                    case LEN_HH: {
                        signed char *dest = va_arg(*args, signed char *);

                        if (dest != NULL)
                            *dest = (signed char) count;
                        break;
                    }
                    case LEN_H: {
                        short *dest = va_arg(*args, short *);

                        if (dest != NULL)
                            *dest = (short) count;
                        break;
                    }
                    case LEN_L: {
                        long *dest = va_arg(*args, long *);

                        if (dest != NULL)
                            *dest = (long) count;
                        break;
                    }
                    case LEN_LL: {
                        long long *dest = va_arg(*args, long long *);

                        if (dest != NULL)
                            *dest = (long long) count;
                        break;
                    }
                    case LEN_J: {
                        intmax_t *dest = va_arg(*args, intmax_t *);

                        if (dest != NULL)
                            *dest = (intmax_t) count;
                        break;
                    }
                    case LEN_Z:
                    case LEN_T: {
                        ptrdiff_t *dest = va_arg(*args, ptrdiff_t *);

                        if (dest != NULL)
                            *dest = count;
                        break;
                    }
                    default: {
                        int *dest = va_arg(*args, int *);

                        if (dest != NULL)
                            *dest = (int) count;
                        break;
                    }
                }
            }
            continue;
        }

        if (conv == 'c') {
            size_t count = width_set ? width : 1;

            if (length == LEN_L) {
                const char     *scan = s;
                size_t          produced = 0;
                size_t          index;
                seider_wchar_t *dest = NULL;

                while (produced < count) {
                    uint32_t codepoint;
                    size_t   consumed;
                    size_t   units;

                    if (*scan == '\0') {
                        input_failure = 1;
                        break;
                    }
                    consumed = utf8_decode_codepoint(scan, &codepoint);
                    units = store_wide_codepoint(NULL, codepoint, 0);
                    if (produced + units > count)
                        break;
                    produced += units;
                    scan += consumed;
                }
                if (produced < count)
                    break;
                if (!suppress)
                    dest = va_arg(*args, seider_wchar_t *);
                scan = s;
                index = 0;
                while (index < count) {
                    uint32_t codepoint;
                    size_t   consumed = utf8_decode_codepoint(scan, &codepoint);

                    index += store_wide_codepoint(dest, codepoint, dest != NULL);
                    scan += consumed;
                }
                s = scan;
                if (!suppress)
                    matches++;
            } else {
                size_t available = 0;
                size_t i;
                char  *dest = NULL;

                while (available < count && s[available] != '\0')
                    available++;
                if (available < count) {
                    input_failure = 1;
                    break;
                }
                if (!suppress)
                    dest = va_arg(*args, char *);
                if (dest != NULL) {
                    for (i = 0; i < count; i++)
                        dest[i] = s[i];
                }
                s += count;
                if (!suppress)
                    matches++;
            }
            continue;
        }

        if (conv == 's') {
            char           *dest = NULL;
            seider_wchar_t *wide_dest = NULL;
            size_t          count = 0;

            while (is_space_char(*s))
                s++;
            if (*s == '\0') {
                input_failure = 1;
                break;
            }
            if (length == LEN_L) {
                const char *scan = s;
                size_t      index = 0;

                if (!suppress)
                    wide_dest = va_arg(*args, seider_wchar_t *);
                while (*scan != '\0' && (!width_set || index < width)) {
                    uint32_t codepoint;
                    size_t   consumed = utf8_decode_codepoint(scan, &codepoint);
                    size_t   units;

                    if (is_wide_space(codepoint))
                        break;
                    units = store_wide_codepoint(NULL, codepoint, 0);
                    if (width_set && index + units > width)
                        break;
                    if (wide_dest != NULL && index < (size_t) -1 - units)
                        store_wide_codepoint(wide_dest + index, codepoint, 1);
                    index += units;
                    scan += consumed;
                }
                if (index == 0)
                    break;
                s = scan;
                if (!suppress) {
                    if (wide_dest != NULL)
                        wide_dest[index] = 0;
                    matches++;
                }
                continue;
            }
            if (!suppress)
                dest = va_arg(*args, char *);
            while (*s != '\0' && !is_space_char(*s) && (!width_set || count < width)) {
                if (dest != NULL)
                    dest[count] = *s;
                count++;
                s++;
            }
            if (count == 0)
                break;
            if (dest != NULL)
                dest[count] = '\0';
            if (!suppress)
                matches++;
            continue;
        }

        if (conv == '[') {
            unsigned char   set[256];
            int             inverted = 0;
            char           *dest = NULL;
            seider_wchar_t *wide_dest = NULL;
            size_t          count = 0;

            if (!parse_scanset(&f, set, &inverted))
                break;
            if (*s == '\0') {
                input_failure = 1;
                break;
            }
            if (length == LEN_L) {
                const char *scan = s;
                size_t      index = 0;

                if (!suppress)
                    wide_dest = va_arg(*args, seider_wchar_t *);
                while (*scan != '\0' && (!width_set || index < width)) {
                    uint32_t codepoint;
                    size_t   consumed = utf8_decode_codepoint(scan, &codepoint);
                    size_t   units;
                    int      member = codepoint <= 255u ? set[codepoint] != 0 : inverted != 0;

                    if (!member)
                        break;
                    units = store_wide_codepoint(NULL, codepoint, 0);
                    if (width_set && index + units > width)
                        break;
                    if (wide_dest != NULL && index < (size_t) -1 - units)
                        store_wide_codepoint(wide_dest + index, codepoint, 1);
                    index += units;
                    scan += consumed;
                }
                if (index == 0)
                    break;
                s = scan;
                if (!suppress) {
                    if (wide_dest != NULL)
                        wide_dest[index] = 0;
                    matches++;
                }
            } else {
                if (!set[(unsigned char) *s])
                    break;
                if (!suppress)
                    dest = va_arg(*args, char *);
                while (*s != '\0' && set[(unsigned char) *s] && (!width_set || count < width)) {
                    if (dest != NULL)
                        dest[count] = *s;
                    count++;
                    s++;
                }
                if (count == 0)
                    break;
                if (dest != NULL)
                    dest[count] = '\0';
                if (!suppress)
                    matches++;
            }
            continue;
        }

        if (conv == 'f' || conv == 'F' || conv == 'e' || conv == 'E' || conv == 'g' || conv == 'G' || conv == 'a' ||
            conv == 'A') {
            double      value = 0.0;
            long double long_value = 0.0L;
            int         want_long_double = length == LEN_BIG_L;

            while (is_space_char(*s))
                s++;
            if (*s == '\0') {
                input_failure = 1;
                break;
            }
            {
                int status = parse_float_token(&s, width_set, width, &value, &long_value, want_long_double);

                if (status < 0) {
                    input_failure = 1;
                    break;
                }
                if (status == 0)
                    break;
            }
            if (!suppress) {
                if (length == LEN_BIG_L) {
                    long double *dest = va_arg(*args, long double *);

                    if (dest != NULL)
                        *dest = long_value;
                } else if (length == LEN_L) {
                    double *dest = va_arg(*args, double *);

                    if (dest != NULL)
                        *dest = value;
                } else {
                    float *dest = va_arg(*args, float *);

                    if (dest != NULL)
                        *dest = (float) value;
                }
                matches++;
            }
            continue;
        }

        if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'o' || conv == 'x' || conv == 'X' || conv == 'b' ||
            conv == 'B' || conv == 'p') {
            int       base = 10;
            int       is_signed = 0;
            int       actual_base;
            int       negative = 0;
            size_t    consumed = 0;
            size_t    digits = 0;
            uintmax_t value = 0;
            uintmax_t result;

            if (conv == 'd' || conv == 'i') {
                base = conv == 'i' ? 0 : 10;
                is_signed = 1;
            } else if (conv == 'o') {
                base = 8;
            } else if (conv == 'x' || conv == 'X' || conv == 'p') {
                base = 16;
            } else if (conv == 'b' || conv == 'B') {
                base = 2;
            }

            while (is_space_char(*s))
                s++;
            if (*s == '\0') {
                input_failure = 1;
                break;
            }
            if ((!width_set || consumed < width) && (*s == '+' || *s == '-')) {
                if (*s == '-')
                    negative = 1;
                s++;
                consumed++;
            }
            if (width_set && consumed >= width)
                break;
            if (*s == '\0') {
                input_failure = 1;
                break;
            }

            actual_base = base;
            if (base == 0) {
                if (*s == '0') {
                    if ((!width_set || consumed + 1u < width) && (s[1] == 'x' || s[1] == 'X')) {
                        actual_base = 16;
                        s += 2;
                        consumed += 2;
                    } else if ((!width_set || consumed + 1u < width) && (s[1] == 'b' || s[1] == 'B') &&
                               (!width_set || consumed + 2u < width) && digit_value(s[2]) >= 0 &&
                               digit_value(s[2]) < 2) {
                        actual_base = 2;
                        s += 2;
                        consumed += 2;
                    } else {
                        actual_base = 8;
                    }
                } else {
                    actual_base = 10;
                }
            } else if (base == 16) {
                if (*s == '0' && (!width_set || consumed + 1u < width) && (s[1] == 'x' || s[1] == 'X')) {
                    s += 2;
                    consumed += 2;
                }
            } else if (base == 2) {
                if (*s == '0' && (!width_set || consumed + 1u < width) && (s[1] == 'b' || s[1] == 'B')) {
                    s += 2;
                    consumed += 2;
                }
            }

            while (*s != '\0' && (!width_set || consumed < width)) {
                int digit = digit_value(*s);
                if (digit < 0 || digit >= actual_base)
                    break;
                if (value > ((uintmax_t) -1 - (uintmax_t) digit) / (uintmax_t) actual_base)
                    value = (uintmax_t) -1;
                else
                    value = value * (uintmax_t) actual_base + (uintmax_t) digit;
                s++;
                consumed++;
                digits++;
            }

            if (digits == 0) {
                if (*s == '\0')
                    input_failure = 1;
                break;
            }

            result = negative ? (uintmax_t) 0 - value : value;
            if (!suppress) {
                if (conv == 'p') {
                    void **dest = va_arg(*args, void **);

                    if (dest != NULL)
                        *dest = (void *) (uintptr_t) result;
                } else {
                    store_integer(args, length, is_signed, result);
                }
                matches++;
            }
            continue;
        }

        break;
    }

    if (input_failure && matches == 0)
        return -1;
    return matches;
}

int vsscanf(const char *str, const char *fmt, va_list args) {
    va_list copy;
    int     result;

    va_copy(copy, args);
    result = vsscanf_core(str, fmt, &copy);
    va_end(copy);
    return result;
}

int sscanf(const char *str, const char *fmt, ...) {
    va_list args;
    int     result;

    va_start(args, fmt);
    result = vsscanf(str, fmt, args);
    va_end(args);
    return result;
}
