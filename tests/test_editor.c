/* Editörün konsoldan bağımsız kısmının testleri. Çalıştırmak için: build.bat test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/cursor.h"
#include "../src/editor.h"
#include "../src/file.h"
#include "../src/utf8.h"

static int checks, failures;

#define CHECK(condition) check((condition) != 0, #condition, __LINE__)

static void check(int ok, const char *text, int line)
{
    checks++;
    if (!ok)
    {
        failures++;
        printf("HATA satir %d: %s\n", line, text);
    }
}

static Editor open_text(const char *text)
{
    Editor ed;
    if (!editor_init(&ed) || !editor_set_text(&ed, text, (int)strlen(text)))
        exit(2);
    return ed;
}

static void type(Editor *ed, const char *text)
{
    int length = (int)strlen(text);
    for (int i = 0; i < length;)
    {
        int next = utf8_next(text, length, i);
        editor_type(ed, text + i, next - i);
        i = next;
    }
}

static int text_is(const Editor *ed, const char *text)
{
    return ed->buffer.length == (int)strlen(text) && strcmp(ed->buffer.data, text) == 0;
}

static void test_turkish_letters(void)
{
    Editor ed = open_text("çğış");
    editor_move(&ed, MOVE_RIGHT, 0);
    CHECK(ed.cursor == 2); /* harfin ortasında durmaz */
    editor_delete(&ed, 0);
    CHECK(text_is(&ed, "çış"));
    editor_move(&ed, MOVE_LINE_END, 0);
    editor_backspace(&ed, 0);
    CHECK(text_is(&ed, "çı"));
    CHECK(cursor_column(&ed.buffer, ed.cursor) == 2);
    editor_free(&ed);
}

static void test_up_down_keep_column(void)
{
    Editor ed = open_text("uzun satır\nkısa\nüçüncü satır");
    for (int i = 0; i < 8; i++)
        editor_move(&ed, MOVE_RIGHT, 0);
    editor_move(&ed, MOVE_DOWN, 0);
    CHECK(cursor_column(&ed.buffer, ed.cursor) == 4); /* kısa satırın sonu */
    editor_move(&ed, MOVE_DOWN, 0);
    CHECK(cursor_column(&ed.buffer, ed.cursor) == 8); /* eski sütun geri gelir */
    editor_move(&ed, MOVE_DOWN, 0);
    CHECK(cursor_line(&ed.buffer, ed.cursor) == 2);
    editor_free(&ed);
}

static void test_undo_by_word(void)
{
    Editor ed = open_text("");
    type(&ed, "bir iki üç");
    editor_undo(&ed);
    CHECK(text_is(&ed, "bir iki "));
    editor_undo(&ed);
    CHECK(text_is(&ed, "bir "));
    editor_redo(&ed);
    CHECK(text_is(&ed, "bir iki "));
    type(&ed, "x");
    CHECK(!editor_redo(&ed)); /* yeni yazı yazılınca yineleme biter */
    editor_free(&ed);
}

static void test_undo_selection_and_replace(void)
{
    Editor ed = open_text("ali okula git, ali eve gel");
    editor_select(&ed, 4, 10);
    editor_backspace(&ed, 0);
    CHECK(text_is(&ed, "ali git, ali eve gel"));
    CHECK(editor_replace_all(&ed, "ali", "Ayşe") == 2);
    CHECK(text_is(&ed, "Ayşe git, Ayşe eve gel"));
    editor_undo(&ed); /* toplu değiştirme tek adımda geri gelir */
    CHECK(text_is(&ed, "ali git, ali eve gel"));
    editor_undo(&ed);
    CHECK(text_is(&ed, "ali okula git, ali eve gel"));
    CHECK(editor_replace_all(&ed, "yok", "x") == 0);
    editor_free(&ed);
}

static void test_modified(void)
{
    Editor ed = open_text("a");
    CHECK(!editor_modified(&ed));
    type(&ed, "b");
    CHECK(editor_modified(&ed));
    editor_undo(&ed);
    CHECK(!editor_modified(&ed)); /* geri alınca dosyayla yine aynı */
    type(&ed, "b");
    editor_mark_saved(&ed);
    type(&ed, "c"); /* kayıttan sonraki harf önceki adıma katılmaz */
    CHECK(editor_modified(&ed));
    editor_undo(&ed);
    CHECK(!editor_modified(&ed));
    editor_undo(&ed);
    type(&ed, "z");
    CHECK(editor_modified(&ed));
    editor_undo(&ed);
    CHECK(editor_modified(&ed)); /* kayıtlı hal artık geçmişte yok */
    editor_free(&ed);
}

static void test_find(void)
{
    int current;
    Editor ed = open_text("İSTANBUL ıstanbul Ankara istanbul");
    strcpy(ed.query, "istanbul");
    CHECK(editor_match_count(&ed, &current) == 3);
    CHECK(editor_find(&ed, 0, 1) && ed.anchor == 0);
    CHECK(editor_find(&ed, 0, -1)); /* baştan geriye gidince sondakine döner */
    editor_match_count(&ed, &current);
    CHECK(current == 3);
    CHECK(editor_find(&ed, ed.cursor, 1) && ed.anchor == 0);
    strcpy(ed.query, "ANKARA");
    CHECK(editor_find(&ed, 0, 1));
    strcpy(ed.query, "izmir");
    CHECK(!editor_find(&ed, 0, 1) && !editor_find(&ed, 5, -1));
    editor_free(&ed);

    ed = open_text("");
    strcpy(ed.query, "a");
    CHECK(!editor_find(&ed, 0, 1) && !editor_find(&ed, 0, -1));
    editor_free(&ed);
}

/* Rastgele işlemlerden sonra hepsini geri almak ilk metni, yinelemek son metni vermeli */
static void test_random_undo(void)
{
    static const char *const pieces[] = {"a", "ş", " ", "\n", "İ", "😀", "\t"};
    srand(7);
    for (int round = 0; round < 300; round++)
    {
        const char *first = "ilk satır\nikinci ğüş\n";
        Editor ed = open_text(first);
        for (int step = 0; step < 60; step++)
        {
            const char *piece = pieces[rand() % 7];
            switch (rand() % 8)
            {
            case 0: case 1: case 2: editor_type(&ed, piece, (int)strlen(piece)); break;
            case 3: editor_backspace(&ed, rand() % 4 == 0); break;
            case 4: editor_delete(&ed, rand() % 4 == 0); break;
            case 5: case 6: editor_move(&ed, (Move)(rand() % 12), rand() % 2); break;
            case 7: rand() % 2 ? editor_insert(&ed, "yapış\ntır", 11) : editor_undo(&ed); break;
            }
            if (!utf8_valid(ed.buffer.data, ed.buffer.length) || ed.cursor > ed.buffer.length)
            {
                CHECK(!"metin bozuldu");
                break;
            }
        }
        while (editor_redo(&ed))
            ;
        char *last = malloc((size_t)ed.buffer.length + 1);
        strcpy(last, ed.buffer.data);
        while (editor_undo(&ed))
            ;
        CHECK(text_is(&ed, first));
        while (editor_redo(&ed))
            ;
        CHECK(text_is(&ed, last));
        free(last);
        editor_free(&ed);
    }
}

static void write_file(const char *path, const char *data, size_t size)
{
    FILE *fp = fopen(path, "wb");
    if (!fp || fwrite(data, 1, size, fp) != size || fclose(fp) != 0)
        exit(2);
}

static int file_is(const char *path, const char *data, size_t size)
{
    char read[256];
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return 0;
    size_t n = fread(read, 1, sizeof read, fp);
    fclose(fp);
    return n == size && memcmp(read, data, size) == 0;
}

static void test_files(void)
{
    const char *path = "test_editor.tmp";
    Editor ed = open_text("");
    FileFormat format;

    write_file(path, "bir\r\niki\r\n", 10);
    CHECK(file_open(&ed, path, &format) == FILE_OK && format.crlf && text_is(&ed, "bir\niki\n"));
    CHECK(file_save(&ed, path, &format) && file_is(path, "bir\r\niki\r\n", 10));

    write_file(path, "\xEF\xBB\xBF" "a\nb", 6);
    CHECK(file_open(&ed, path, &format) == FILE_OK && format.bom && !format.crlf && text_is(&ed, "a\nb"));
    CHECK(file_save(&ed, path, &format) && file_is(path, "\xEF\xBB\xBF" "a\nb", 6));

    write_file(path, "\xFE\xF0\xFD", 3); /* eski kodlamada "şğı" */
    CHECK(file_open(&ed, path, &format) == FILE_CONVERTED && text_is(&ed, "şğı"));

    write_file(path, "MZ\0\1", 4);
    CHECK(file_open(&ed, path, &format) == FILE_NOT_TEXT && text_is(&ed, "şğı")); /* açık metin durur */
    remove(path);
    CHECK(file_open(&ed, path, &format) == FILE_NOT_FOUND);
    CHECK(!file_save(&ed, "olmayan-klasor\\a.txt", &format));

    CHECK(file_save(&ed, "test_ığüş.tmp", &format) && file_exists("test_ığüş.tmp"));
    CHECK(file_open(&ed, "test_ığüş.tmp", &format) == FILE_OK);
    _wremove(L"test_\u0131\u011F\u00FC\u015F.tmp");
    editor_free(&ed);
}

int main(void)
{
    test_turkish_letters();
    test_up_down_keep_column();
    test_undo_by_word();
    test_undo_selection_and_replace();
    test_modified();
    test_find();
    test_random_undo();
    test_files();
    printf("%d kontrol, %d hata\n", checks, failures);
    return failures != 0;
}
