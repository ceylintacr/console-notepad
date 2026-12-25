#ifndef UNDO_H
#define UNDO_H

typedef enum
{
    EDIT_SINGLE,    /* tek başına bir adım: yapıştırma, seçileni silme, toplu değiştirme */
    EDIT_TYPE,      /* ard arda yazılan harfler kelime kelime birleşir */
    EDIT_BACKSPACE,
    EDIT_DELETE
} EditKind;

/* pos konumunda removed gitti, yerine added geldi. Geri almak bunun tersini yapmaktır. */
typedef struct Edit
{
    EditKind kind;
    int pos;
    char *removed;
    int removed_length;
    char *added;
    int added_length;
    int cursor_before;
    int cursor_after;
} Edit;

typedef struct UndoStack
{
    Edit *items;
    int count;     /* kayıtlı adım sayısı */
    int done;      /* bunların kaçı şu an uygulanmış; sonrası yinelenebilir */
    int capacity;
    int saved;     /* dosya kaydedildiğinde done kaçtı; o hale dönülemiyorsa -1 */
    int closed;    /* 1 ise sıradaki harf öncekiyle birleşmez */
} UndoStack;

void undo_init(UndoStack *st);
void undo_free(UndoStack *st);
int undo_record(UndoStack *st, EditKind kind, int pos, const char *removed, int removed_length,
                const char *added, int added_length, int cursor_before, int cursor_after);
const Edit *undo_back(UndoStack *st);
const Edit *undo_forward(UndoStack *st);

#endif
