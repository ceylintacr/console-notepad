#ifndef BUFFER_H
#define BUFFER_H

/* Metnin tamamı tek parça bellekte durur. data her zaman '\0' ile biter. */
typedef struct Buffer
{
    char *data;
    int length;
    int capacity;
} Buffer;

int buffer_init(Buffer *buf);
void buffer_free(Buffer *buf);

/* pos'tan itibaren remove baytı siler, yerine text'i koyar. Bellek yetmezse 0 döner ve metin değişmez. */
int buffer_replace(Buffer *buf, int pos, int remove, const char *text, int length);

#endif
