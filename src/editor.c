#include <stdlib.h>
#include <string.h>

#include "cursor.h"
#include "editor.h"
#include "utf8.h"

int editor_init(Editor *ed)
{
    memset(ed, 0, sizeof *ed);
    ed->anchor = ed->goal_column = -1;
    ed->page = 1;
    undo_init(&ed->undo);
    return buffer_init(&ed->buffer);
}

void editor_free(Editor *ed)
{
    buffer_free(&ed->buffer);
    undo_free(&ed->undo);
}

int editor_set_text(Editor *ed, const char *text, int length)
{
    if (!buffer_replace(&ed->buffer, 0, ed->buffer.length, text, length))
        return 0;
    undo_free(&ed->undo);
    ed->cursor = ed->top_line = ed->left_column = 0;
    ed->anchor = ed->goal_column = -1;
    ed->query[0] = '\0';
    return 1;
}

int editor_modified(const Editor *ed)
{
    return ed->undo.done != ed->undo.saved;
}

void editor_mark_saved(Editor *ed)
{
    ed->undo.saved = ed->undo.done;
}

/* ---------- imleç ve seçim ---------- */

int editor_selection(const Editor *ed, int *start, int *end)
{
    *start = *end = ed->cursor;
    if (ed->anchor < 0 || ed->anchor == ed->cursor)
        return 0;
    if (ed->anchor < ed->cursor)
        *start = ed->anchor;
    else
        *end = ed->anchor;
    return 1;
}

void editor_select(Editor *ed, int start, int end)
{
    ed->anchor = start;
    ed->cursor = end;
    ed->goal_column = -1;
    ed->undo.closed = 1;
}

void editor_select_all(Editor *ed)
{
    editor_select(ed, 0, ed->buffer.length);
}

static void move_lines(Editor *ed, int count)
{
    const Buffer *buf = &ed->buffer;
    int column = ed->goal_column >= 0 ? ed->goal_column : cursor_column(buf, ed->cursor);
    int start = cursor_line_start(buf, ed->cursor);

    for (; count < 0 && start > 0; count++)
        start = cursor_line_start(buf, start - 1);
    for (; count > 0; count--)
    {
        int end = cursor_line_end(buf, start);
        if (end == buf->length)
            break;
        start = end + 1;
    }
    ed->cursor = cursor_at_column(buf, start, column);
    ed->goal_column = column;
}

void editor_move(Editor *ed, Move move, int select)
{
    const Buffer *buf = &ed->buffer;
    int start, end;
    int selected = editor_selection(ed, &start, &end);

    ed->undo.closed = 1;
    if (select && ed->anchor < 0)
        ed->anchor = ed->cursor;
    if (!select)
        ed->anchor = -1;

    switch (move)
    {
    case MOVE_UP:        move_lines(ed, -1); return;
    case MOVE_DOWN:      move_lines(ed, 1); return;
    case MOVE_PAGE_UP:   move_lines(ed, -ed->page); return;
    case MOVE_PAGE_DOWN: move_lines(ed, ed->page); return;
    case MOVE_LEFT:       ed->cursor = selected && !select ? start : utf8_prev(buf->data, ed->cursor); break;
    case MOVE_RIGHT:      ed->cursor = selected && !select ? end : utf8_next(buf->data, buf->length, ed->cursor); break;
    case MOVE_WORD_LEFT:  ed->cursor = cursor_word_left(buf, ed->cursor); break;
    case MOVE_WORD_RIGHT: ed->cursor = cursor_word_right(buf, ed->cursor); break;
    case MOVE_LINE_START: ed->cursor = cursor_line_start(buf, ed->cursor); break;
    case MOVE_LINE_END:   ed->cursor = cursor_line_end(buf, ed->cursor); break;
    case MOVE_TEXT_START: ed->cursor = 0; break;
    case MOVE_TEXT_END:   ed->cursor = buf->length; break;
    }
    ed->goal_column = -1;
}

/* ---------- metni değiştirme ---------- */

/* Metni değiştiren her şey buradan geçer; geri alma bu sayede hiçbir işlemi kaçırmaz. */
static int apply(Editor *ed, EditKind kind, int pos, int remove, const char *text, int length)
{
    char *removed = malloc((size_t)remove + 1);
    if (!removed)
        return 0;
    memcpy(removed, ed->buffer.data + pos, (size_t)remove);

    if (!buffer_replace(&ed->buffer, pos, remove, text, length))
    {
        free(removed);
        return 0;
    }
    if (!undo_record(&ed->undo, kind, pos, removed, remove, text, length, ed->cursor, pos + length))
    {
        undo_free(&ed->undo); /* kayıt tutulamadı: eksik geçmiş metni bozar, hiç olmaması daha iyi */
        ed->undo.saved = -1;
    }
    free(removed);
    ed->cursor = pos + length;
    ed->anchor = ed->goal_column = -1;
    return 1;
}

int editor_insert(Editor *ed, const char *text, int length)
{
    int start, end;
    editor_selection(ed, &start, &end);
    if (length == 0 && start == end)
        return 1;
    return apply(ed, EDIT_SINGLE, start, end - start, text, length);
}

int editor_type(Editor *ed, const char *text, int length)
{
    int start, end;
    if (editor_selection(ed, &start, &end))
        return apply(ed, EDIT_SINGLE, start, end - start, text, length);
    return apply(ed, EDIT_TYPE, ed->cursor, 0, text, length);
}

int editor_backspace(Editor *ed, int word)
{
    int start, end;
    if (editor_selection(ed, &start, &end))
        return apply(ed, EDIT_SINGLE, start, end - start, "", 0);
    if (ed->cursor == 0)
        return 1;
    start = word ? cursor_word_left(&ed->buffer, ed->cursor) : utf8_prev(ed->buffer.data, ed->cursor);
    return apply(ed, word ? EDIT_SINGLE : EDIT_BACKSPACE, start, ed->cursor - start, "", 0);
}

int editor_delete(Editor *ed, int word)
{
    int start, end;
    if (editor_selection(ed, &start, &end))
        return apply(ed, EDIT_SINGLE, start, end - start, "", 0);
    if (ed->cursor == ed->buffer.length)
        return 1;
    end = word ? cursor_word_right(&ed->buffer, ed->cursor)
               : utf8_next(ed->buffer.data, ed->buffer.length, ed->cursor);
    return apply(ed, word ? EDIT_SINGLE : EDIT_DELETE, ed->cursor, end - ed->cursor, "", 0);
}

int editor_undo(Editor *ed)
{
    const Edit *e = undo_back(&ed->undo);
    if (!e)
        return 0;
    if (!buffer_replace(&ed->buffer, e->pos, e->added_length, e->removed, e->removed_length))
    {
        ed->undo.done++;
        return 0;
    }
    ed->cursor = e->cursor_before;
    ed->anchor = ed->goal_column = -1;
    return 1;
}

int editor_redo(Editor *ed)
{
    const Edit *e = undo_forward(&ed->undo);
    if (!e)
        return 0;
    if (!buffer_replace(&ed->buffer, e->pos, e->removed_length, e->added, e->added_length))
    {
        ed->undo.done--;
        return 0;
    }
    ed->cursor = e->cursor_after;
    ed->anchor = ed->goal_column = -1;
    return 1;
}

/* ---------- arama ---------- */

/* Aramada büyük/küçük harf fark etmez. I, ı, İ ve i de aynı sayılır: "istanbul" yazan İSTANBUL'u bulur. */
static unsigned fold(unsigned cp)
{
    switch (cp)
    {
    case 'I': case 0x130: case 0x131: return 'i';
    case 0x11E: case 0x15E: return cp + 1; /* Ğ Ş */
    }
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7)) /* Ç Ö Ü ... */
        return cp + 32;
    return cp;
}

int editor_match(const Editor *ed, int index)
{
    const Buffer *buf = &ed->buffer;
    int length = (int)strlen(ed->query);

    if (length == 0)
        return -1;
    for (int q = 0; q < length;)
    {
        if (index >= buf->length)
            return -1;
        unsigned want = fold(utf8_decode(ed->query, length, q, &q));
        if (fold(utf8_decode(buf->data, buf->length, index, &index)) != want)
            return -1;
    }
    return index;
}

int editor_find(Editor *ed, int from, int direction)
{
    const Buffer *buf = &ed->buffer;
    if (!ed->query[0] || buf->length == 0)
        return 0;

    int i = from;
    for (int wrapped = 0; wrapped < 2;)
    {
        if (direction < 0)
        {
            if (i == 0)
            {
                i = buf->length;
                wrapped++;
            }
            i = utf8_prev(buf->data, i);
        }
        int end = i < buf->length ? editor_match(ed, i) : -1;
        if (end >= 0)
        {
            editor_select(ed, i, end);
            return 1;
        }
        if (direction > 0)
        {
            i = utf8_next(buf->data, buf->length, i);
            if (i >= buf->length)
            {
                i = 0;
                wrapped++;
            }
        }
    }
    return 0;
}

int editor_match_count(const Editor *ed, int *current)
{
    int start, end, count = 0;
    editor_selection(ed, &start, &end);
    *current = 0;
    for (int i = 0; ed->query[0] && i < ed->buffer.length;)
    {
        int match = editor_match(ed, i);
        if (match >= 0)
        {
            count++;
            if (i == start && match == end)
                *current = count;
        }
        i = match >= 0 ? match : utf8_next(ed->buffer.data, ed->buffer.length, i);
    }
    return count;
}

/* Değiştirme aramadan titizdir: yalnızca harfi harfine aynı olanı değiştirir.
   Yeni metin bir kerede hazırlanır, geri almak da tek adım sürer. */
int editor_replace_all(Editor *ed, const char *from, const char *to)
{
    int from_length = (int)strlen(from), to_length = (int)strlen(to), count = 0;
    int first = -1, last = 0;
    if (from_length == 0)
        return 0;

    for (int i = 0; i + from_length <= ed->buffer.length;)
    {
        if (memcmp(ed->buffer.data + i, from, (size_t)from_length) != 0)
        {
            i++;
            continue;
        }
        if (first < 0)
            first = i;
        count++;
        i += from_length;
        last = i;
    }
    if (count == 0)
        return 0;

    Buffer result;
    if (!buffer_init(&result))
        return -1;
    int ok = 1;
    for (int i = first; ok && i < last;)
    {
        int is_match = i + from_length <= last && memcmp(ed->buffer.data + i, from, (size_t)from_length) == 0;
        ok = is_match ? buffer_replace(&result, result.length, 0, to, to_length)
                      : buffer_replace(&result, result.length, 0, ed->buffer.data + i, 1);
        i += is_match ? from_length : 1;
    }
    ok = ok && apply(ed, EDIT_SINGLE, first, last - first, result.data, result.length);
    buffer_free(&result);
    return ok ? count : -1;
}
