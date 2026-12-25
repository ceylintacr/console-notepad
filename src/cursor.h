#ifndef CURSOR_H
#define CURSOR_H

#include "buffer.h"

#define TAB_WIDTH 4

/* İmleç, metnin içinde bir bayt konumudur. Buradaki fonksiyonlar bir konumdan yenisini hesaplar. */
int cursor_line_start(const Buffer *buf, int index);
int cursor_line_end(const Buffer *buf, int index);
int cursor_word_left(const Buffer *buf, int index);
int cursor_word_right(const Buffer *buf, int index);

int cursor_line(const Buffer *buf, int index);                      /* kaçıncı satır, 0'dan başlar */
int cursor_line_index(const Buffer *buf, int line);                 /* o satırın başladığı konum */
int cursor_column(const Buffer *buf, int index);                    /* ekrandaki sütun, 0'dan başlar */
int cursor_at_column(const Buffer *buf, int line_start, int column); /* satırda o sütuna denk gelen konum */
int cursor_advance(unsigned cp, int column);                        /* harf yazıldıktan sonraki sütun */

#endif
