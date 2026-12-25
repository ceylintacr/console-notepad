#include "utf8.h"

static int is_tail(char c)
{
    return ((unsigned char)c & 0xC0) == 0x80;
}

/* Bozuk bayt görürse next = i + 1 yapıp U+FFFD döndürür, böylece hiçbir dosyada takılmaz. */
unsigned utf8_decode(const char *s, int len, int i, int *next)
{
    unsigned char c = (unsigned char)s[i];
    int extra = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
    static const unsigned smallest[4] = {0, 0x80, 0x800, 0x10000};

    *next = i + 1;
    if (extra == 0)
        return c;
    if (extra < 0 || i + extra >= len)
        return 0xFFFD;

    unsigned cp = c & (0x3Fu >> extra);
    for (int k = 1; k <= extra; k++)
    {
        if (!is_tail(s[i + k]))
            return 0xFFFD;
        cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
    }
    if (cp < smallest[extra] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return 0xFFFD;

    *next = i + extra + 1;
    return cp;
}

int utf8_next(const char *s, int len, int i)
{
    int next;
    if (i >= len)
        return len;
    utf8_decode(s, len, i, &next);
    return next;
}

int utf8_prev(const char *s, int i)
{
    if (i <= 0)
        return 0;
    for (int back = 4; back > 1; back--) /* tam bir harf i'de bitiyorsa başına git */
    {
        int next;
        if (i - back >= 0 && !is_tail(s[i - back]))
        {
            utf8_decode(s, i, i - back, &next);
            if (next == i)
                return i - back;
        }
    }
    return i - 1;
}

int utf8_encode(unsigned cp, char out[4])
{
    if (cp < 0x80)
    {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800)
    {
        out[0] = (char)(0xC0 | cp >> 6);
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000)
    {
        out[0] = (char)(0xE0 | cp >> 12);
        out[1] = (char)(0x80 | (cp >> 6 & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | cp >> 18);
    out[1] = (char)(0x80 | (cp >> 12 & 0x3F));
    out[2] = (char)(0x80 | (cp >> 6 & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

int utf8_valid(const char *s, int len)
{
    for (int i = 0; i < len;)
    {
        int next;
        if (utf8_decode(s, len, i, &next) == 0xFFFD && next == i + 1)
            return 0;
        i = next;
    }
    return 1;
}

int utf8_width(unsigned cp)
{
    if ((cp >= 0x300 && cp <= 0x36F) || cp == 0x200B || cp == 0x200D || cp == 0xFEFF || (cp >= 0xFE00 && cp <= 0xFE0F))
        return 0;
    if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE6F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0x1F300 && cp <= 0x1FAFF) || (cp >= 0x20000 && cp <= 0x3FFFD))
        return 2;
    return 1;
}
