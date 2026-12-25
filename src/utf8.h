#ifndef UTF8_H
#define UTF8_H

/* Türkçe harfler UTF-8'de 2 bayt tutar. İmleç bayt bayt değil harf harf gezsin diye. */
int utf8_next(const char *s, int len, int i);  /* sonraki harfin başladığı yer */
int utf8_prev(const char *s, int i);           /* önceki harfin başladığı yer */
unsigned utf8_decode(const char *s, int len, int i, int *next);
int utf8_encode(unsigned cp, char out[4]);
int utf8_valid(const char *s, int len);
int utf8_width(unsigned cp);                   /* konsolda kapladığı sütun: 0, 1 ya da 2 */

#endif
