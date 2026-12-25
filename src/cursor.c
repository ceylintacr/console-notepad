#include "cursor.h"
#include "utf8.h"

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n';
}

int cursor_line_start(const Buffer *buf, int index)
{
    while (index > 0 && buf->data[index - 1] != '\n')
        index--;
    return index;
}

int cursor_line_end(const Buffer *buf, int index)
{
    while (index < buf->length && buf->data[index] != '\n')
        index++;
    return index;
}

int cursor_word_left(const Buffer *buf, int index)
{
    while (index > 0 && is_space(buf->data[index - 1]))
        index--;
    while (index > 0 && !is_space(buf->data[index - 1]))
        index--;
    return index;
}

int cursor_word_right(const Buffer *buf, int index)
{
    while (index < buf->length && !is_space(buf->data[index]))
        index++;
    while (index < buf->length && is_space(buf->data[index]))
        index++;
    return index;
}

int cursor_line(const Buffer *buf, int index)
{
    int line = 0;
    for (int i = 0; i < index; i++)
        line += buf->data[i] == '\n';
    return line;
}

int cursor_line_index(const Buffer *buf, int line)
{
    int i = 0;
    for (; line > 0 && i < buf->length; i++)
        line -= buf->data[i] == '\n';
    return i;
}

int cursor_advance(unsigned cp, int column)
{
    if (cp == '\t')
        return column + TAB_WIDTH - column % TAB_WIDTH;
    return column + utf8_width(cp);
}

int cursor_column(const Buffer *buf, int index)
{
    int column = 0;
    for (int i = cursor_line_start(buf, index); i < index;)
        column = cursor_advance(utf8_decode(buf->data, buf->length, i, &i), column);
    return column;
}

int cursor_at_column(const Buffer *buf, int line_start, int column)
{
    int i = line_start, x = 0;
    while (i < buf->length && buf->data[i] != '\n')
    {
        int next;
        x = cursor_advance(utf8_decode(buf->data, buf->length, i, &next), x);
        if (x > column)
            break;
        i = next;
    }
    return i;
}
