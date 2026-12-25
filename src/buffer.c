#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "buffer.h"

#define INITIAL_CAPACITY 128

static int buffer_grow(Buffer *buf, int needed)
{
    int capacity = buf->capacity ? buf->capacity : INITIAL_CAPACITY;

    while (capacity < needed)
        capacity = capacity > INT_MAX / 2 ? INT_MAX : capacity * 2;
    if (buf->data && capacity == buf->capacity)
        return 1;

    char *data = realloc(buf->data, (size_t)capacity);
    if (!data)
        return 0;
    buf->data = data;
    buf->capacity = capacity;
    return 1;
}

int buffer_init(Buffer *buf)
{
    buf->data = NULL;
    buf->length = 0;
    buf->capacity = 0;
    if (!buffer_grow(buf, 1))
        return 0;
    buf->data[0] = '\0';
    return 1;
}

void buffer_free(Buffer *buf)
{
    free(buf->data);
    buf->data = NULL;
    buf->length = 0;
    buf->capacity = 0;
}

int buffer_replace(Buffer *buf, int pos, int remove, const char *text, int length)
{
    if (pos < 0 || remove < 0 || length < 0 || pos > buf->length || remove > buf->length - pos)
        return 0;
    if (length > INT_MAX - 1 - (buf->length - remove))
        return 0;

    int new_length = buf->length - remove + length;
    if (!buffer_grow(buf, new_length + 1))
        return 0;

    memmove(buf->data + pos + length, buf->data + pos + remove, (size_t)(buf->length - pos - remove));
    if (length > 0)
        memcpy(buf->data + pos, text, (size_t)length);
    buf->length = new_length;
    buf->data[new_length] = '\0';
    return 1;
}
