#include <stdlib.h>
#include <string.h>

#include "undo.h"

void undo_init(UndoStack *st)
{
    memset(st, 0, sizeof *st);
}

static void drop_from(UndoStack *st, int first)
{
    for (int i = first; i < st->count; i++)
    {
        free(st->items[i].removed);
        free(st->items[i].added);
    }
    st->count = first;
}

void undo_free(UndoStack *st)
{
    drop_from(st, 0);
    free(st->items);
    undo_init(st);
}

static int is_blank(char c)
{
    return c == ' ' || c == '\t';
}

/* text'i at konumuna ekler */
static int splice(char **data, int *length, int at, const char *text, int n)
{
    char *grown = realloc(*data, (size_t)(*length + n + 1));
    if (!grown)
        return 0;
    memmove(grown + at + n, grown + at, (size_t)(*length - at));
    memcpy(grown + at, text, (size_t)n);
    *data = grown;
    *length += n;
    return 1;
}

/* Yeni değişiklik bir öncekinin devamıysa ona katılır. -1: katılamaz, 0: bellek yetmedi, 1: katıldı */
static int try_merge(UndoStack *st, EditKind kind, int pos, const char *removed, int removed_length,
                     const char *added, int added_length)
{
    if (st->closed || st->done == 0 || st->done == st->saved || kind == EDIT_SINGLE)
        return -1;
    Edit *last = &st->items[st->done - 1];
    if (last->kind != kind)
        return -1;

    if (kind == EDIT_TYPE)
    {
        if (removed_length || last->pos + last->added_length != pos || added[0] == '\n')
            return -1;
        char before = last->added[last->added_length - 1];
        if (before == '\n' || (is_blank(before) && !is_blank(added[0])))
            return -1; /* yeni kelime, yeni adım */
        return splice(&last->added, &last->added_length, last->added_length, added, added_length);
    }
    if (removed[0] == '\n')
        return -1;
    if (kind == EDIT_BACKSPACE && pos + removed_length == last->pos)
    {
        if (!splice(&last->removed, &last->removed_length, 0, removed, removed_length))
            return 0;
        last->pos = pos;
        return 1;
    }
    if (kind == EDIT_DELETE && pos == last->pos)
        return splice(&last->removed, &last->removed_length, last->removed_length, removed, removed_length);
    return -1;
}

int undo_record(UndoStack *st, EditKind kind, int pos, const char *removed, int removed_length,
                const char *added, int added_length, int cursor_before, int cursor_after)
{
    drop_from(st, st->done); /* geri alınmış adımlar artık yinelenemez */
    if (st->saved > st->done)
        st->saved = -1;

    int merged = try_merge(st, kind, pos, removed, removed_length, added, added_length);
    if (merged >= 0)
    {
        if (merged)
            st->items[st->done - 1].cursor_after = cursor_after;
        return merged;
    }

    if (st->count == st->capacity)
    {
        int capacity = st->capacity ? st->capacity * 2 : 64;
        Edit *items = realloc(st->items, (size_t)capacity * sizeof *items);
        if (!items)
            return 0;
        st->items = items;
        st->capacity = capacity;
    }

    Edit e = {kind, pos, malloc((size_t)removed_length + 1), removed_length,
              malloc((size_t)added_length + 1), added_length, cursor_before, cursor_after};
    if (!e.removed || !e.added)
    {
        free(e.removed);
        free(e.added);
        return 0;
    }
    if (removed_length)
        memcpy(e.removed, removed, (size_t)removed_length);
    if (added_length)
        memcpy(e.added, added, (size_t)added_length);

    st->items[st->count++] = e;
    st->done = st->count;
    st->closed = 0;
    return 1;
}

const Edit *undo_back(UndoStack *st)
{
    st->closed = 1;
    return st->done > 0 ? &st->items[--st->done] : NULL;
}

const Edit *undo_forward(UndoStack *st)
{
    st->closed = 1;
    return st->done < st->count ? &st->items[st->done++] : NULL;
}
