#ifndef EDITOR_H
#define EDITOR_H

#include "buffer.h"
#include "undo.h"

#define QUERY_SIZE 128

typedef enum
{
    MOVE_LEFT, MOVE_RIGHT, MOVE_UP, MOVE_DOWN,
    MOVE_WORD_LEFT, MOVE_WORD_RIGHT,
    MOVE_LINE_START, MOVE_LINE_END,
    MOVE_PAGE_UP, MOVE_PAGE_DOWN,
    MOVE_TEXT_START, MOVE_TEXT_END
} Move;

/* Düzenlenen metin ve durumu. Konsola yazmaz, tuş okumaz; bu yüzden testlerde tek başına çalışır. */
typedef struct Editor
{
    Buffer buffer;
    UndoStack undo;
    int cursor;
    int anchor;      /* seçimin başladığı yer, seçim yoksa -1 */
    int goal_column; /* yukarı/aşağı giderken korunmak istenen sütun, yoksa -1 */

    int top_line;    /* ekranda görünen ilk satır ve sütun */
    int left_column;
    int page;        /* ekrana sığan satır sayısı */

    char query[QUERY_SIZE]; /* aranan kelime, arama yoksa boş */
} Editor;

int editor_init(Editor *ed);
void editor_free(Editor *ed);
int editor_set_text(Editor *ed, const char *text, int length); /* yeni dosya: geçmiş sıfırlanır */

int editor_modified(const Editor *ed);
void editor_mark_saved(Editor *ed);

void editor_move(Editor *ed, Move move, int select);
void editor_select(Editor *ed, int start, int end);
void editor_select_all(Editor *ed);
int editor_selection(const Editor *ed, int *start, int *end); /* seçim varsa 1 */

/* Aşağıdakiler bellek yetmezse 0 döner */
int editor_type(Editor *ed, const char *text, int length);   /* klavyeden */
int editor_insert(Editor *ed, const char *text, int length); /* yapıştırma */
int editor_backspace(Editor *ed, int word);
int editor_delete(Editor *ed, int word);

int editor_undo(Editor *ed); /* geri alınacak bir şey yoksa 0 */
int editor_redo(Editor *ed);

int editor_match(const Editor *ed, int index);               /* index'te eşleşme varsa bittiği yer, yoksa -1 */
int editor_find(Editor *ed, int from, int direction);        /* bulursa seçer; sona gelince başa döner */
int editor_match_count(const Editor *ed, int *current);
int editor_replace_all(Editor *ed, const char *from, const char *to); /* değişen yer sayısı, bellek yetmezse -1 */

#endif
