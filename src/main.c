#include <windows.h>
#include <shellapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "editor.h"
#include "file.h"
#include "file_browser.h"
#include "screen.h"
#include "utf8.h"

/* Programın durumu: metin, ekran ve açık dosya */
typedef struct App
{
    Editor editor;
    Screen screen;
    char path[PATH_SIZE]; /* boşsa metin henüz bir dosyaya bağlı değil */
    FileFormat format;
    char message[256];    /* durum satırında bir sonraki tuşa kadar durur */
    int running;
} App;

static const FileFormat NEW_FILE = {1, 0}; /* Windows satır sonu, BOM yok */

static void draw(App *app, const Prompt *prompt)
{
    const char *slash = strrchr(app->path, '\\'), *name = slash ? slash + 1 : app->path;
    screen_editor(&app->screen, &app->editor, name[0] ? name : "Adsız",
                  app->message[0] ? app->message : NULL, prompt);
}

/* ---------- alt satırdan soru sorma ---------- */

/* Her tuştan sonra on_change çağrılır (aramada yazdıkça bulmak için). Esc: 0, Enter: 1 */
static int ask(App *app, const char *label, char *value, int size, void (*on_change)(App *, void *), void *context)
{
    for (;;)
    {
        Prompt prompt = {label, value};
        draw(app, &prompt);
        Key key = console_read_key();
        int length = (int)strlen(value);

        if (key.code == KEY_ESC || key.code == KEY_ENTER)
        {
            app->message[0] = '\0';
            return key.code == KEY_ENTER;
        }
        if (key.code == KEY_BACKSPACE)
            value[key.ctrl ? 0 : utf8_prev(value, length)] = '\0';
        else if (key.code == KEY_CHAR)
        {
            char bytes[4];
            int n = utf8_encode(key.ch, bytes);
            if (length + n >= size)
                continue;
            memcpy(value + length, bytes, (size_t)n);
            value[length + n] = '\0';
        }
        else
            continue;
        if (on_change)
            on_change(app, context);
    }
}

/* Evet: 1, hayır: 0, vazgeç: -1 */
static int ask_yes_no(App *app, const char *question)
{
    Prompt prompt = {question, ""};
    app->message[0] = '\0';
    for (;;)
    {
        draw(app, &prompt);
        Key key = console_read_key();
        if (key.code == KEY_ESC)
            return -1;
        if (key.code == KEY_CHAR && (key.ch == 'e' || key.ch == 'E'))
            return 1;
        if (key.code == KEY_CHAR && (key.ch == 'h' || key.ch == 'H'))
            return 0;
    }
}

/* ---------- dosya işlemleri ---------- */

static int save_as(App *app)
{
    char folder[PATH_SIZE], name[200] = "", path[PATH_SIZE];
    path_folder(app->path, folder);
    if (!file_browser_folder(&app->screen, folder, folder))
        return 0;
    if (!ask(app, "Dosya adı:", name, sizeof name - 4, NULL, NULL) || !name[0])
        return 0;
    if (strpbrk(name, "\\/:*?\"<>|"))
    {
        snprintf(app->message, sizeof app->message, "Dosya adında \\ / : * ? \" < > | olamaz");
        return 0;
    }
    if (!strchr(name, '.'))
        strcat(name, ".txt");
    if (!path_join(folder, name, path))
    {
        snprintf(app->message, sizeof app->message, "Dosya yolu çok uzun");
        return 0;
    }
    if (strcmp(path, app->path) != 0 && file_exists(path) &&
        ask_yes_no(app, "Bu adda bir dosya var. Üzerine yazılsın mı? [E]vet  [H]ayır") != 1)
        return 0;
    if (!file_save(&app->editor, path, &app->format))
    {
        snprintf(app->message, sizeof app->message, "Kaydedilemedi: bu klasöre yazılamıyor");
        return 0;
    }
    strcpy(app->path, path);
    return 1;
}

static int save(App *app, int as)
{
    if (as || !app->path[0])
    {
        if (!save_as(app))
            return 0;
    }
    else if (!file_save(&app->editor, app->path, &app->format))
    {
        snprintf(app->message, sizeof app->message, "Kaydedilemedi: dosyaya yazılamıyor");
        return 0;
    }
    editor_mark_saved(&app->editor);
    snprintf(app->message, sizeof app->message, "Kaydedildi");
    return 1;
}

/* Kaydedilmemiş yazı varken başka bir şeye geçmeden önce sorar. Devam edilebilirse 1. */
static int may_leave(App *app)
{
    if (!editor_modified(&app->editor))
        return 1;
    int answer = ask_yes_no(app, "Değişiklikler kaydedilsin mi? [E]vet  [H]ayır  [Esc] Vazgeç");
    return answer == 0 || (answer == 1 && save(app, 0));
}

static void open_path(App *app, const char *path)
{
    static const char *const texts[] = {
        [FILE_OK] = "",
        [FILE_CONVERTED] = "Eski Türkçe kodlamadan çevrildi, kaydedince UTF-8 olur",
        [FILE_NOT_FOUND] = "Dosya açılamadı",
        [FILE_NOT_TEXT] = "Bu bir metin dosyası değil",
        [FILE_TOO_BIG] = "Dosya çok büyük (en fazla 64 MB)",
        [FILE_ERROR] = "Dosya okunamadı",
    };
    FileResult result = file_open(&app->editor, path, &app->format);
    snprintf(app->message, sizeof app->message, "%s", texts[result]);
    if (result <= FILE_CONVERTED)
        snprintf(app->path, sizeof app->path, "%s", path);
}

static void open_file(App *app)
{
    char folder[PATH_SIZE], path[PATH_SIZE];
    if (!may_leave(app))
        return;
    path_folder(app->path, folder);
    if (file_browser_open(&app->screen, folder, path))
        open_path(app, path);
}

static void new_file(App *app)
{
    if (!may_leave(app) || !editor_set_text(&app->editor, "", 0))
        return;
    app->path[0] = app->message[0] = '\0';
    app->format = NEW_FILE;
}

/* ---------- arama ve değiştirme ---------- */

static void show_match_count(App *app)
{
    int current, count = editor_match_count(&app->editor, &current);
    if (!app->editor.query[0])
        app->message[0] = '\0';
    else if (count == 0)
        snprintf(app->message, sizeof app->message, "Bulunamadı ");
    else
        snprintf(app->message, sizeof app->message, "%d / %d ", current, count);
}

static void find_while_typing(App *app, void *context)
{
    const int *from = context;
    if (!editor_find(&app->editor, *from, 1))
    {
        app->editor.cursor = *from;
        app->editor.anchor = -1;
    }
    show_match_count(app);
}

static void find_next(App *app, int direction)
{
    int start, end;
    editor_selection(&app->editor, &start, &end);
    editor_find(&app->editor, direction > 0 ? end : start, direction);
    show_match_count(app);
}

static void find(App *app)
{
    Editor *ed = &app->editor;
    int from, end;
    editor_selection(ed, &from, &end);
    ed->query[0] = '\0';
    if (!ask(app, "Ara:", ed->query, sizeof ed->query, find_while_typing, &from))
        ed->query[0] = '\0';
    show_match_count(app);
}

static void replace(App *app)
{
    char from[QUERY_SIZE] = "", to[QUERY_SIZE] = "";
    if (!ask(app, "Değişecek kelime:", from, sizeof from, NULL, NULL) || !from[0] ||
        !ask(app, "Yerine:", to, sizeof to, NULL, NULL))
        return;
    int count = editor_replace_all(&app->editor, from, to);
    if (count > 0)
        snprintf(app->message, sizeof app->message, "%d yerde değiştirildi", count);
    else
        snprintf(app->message, sizeof app->message, count == 0 ? "Bulunamadı" : "Bellek yetmedi");
}

/* ---------- pano ---------- */

static int copy(App *app)
{
    int start, end;
    if (!editor_selection(&app->editor, &start, &end))
        return 0;
    if (clipboard_set(app->editor.buffer.data + start, end - start))
        return 1;
    snprintf(app->message, sizeof app->message, "Panoya kopyalanamadı");
    return 0;
}

static int paste(App *app)
{
    int length = 0;
    char *text = clipboard_get(&length);
    int ok = !text || editor_insert(&app->editor, text, length);
    free(text);
    return ok;
}

/* ---------- tuşlar ---------- */

static int move_for(Key key)
{
    switch (key.code)
    {
    case KEY_LEFT:      return key.ctrl ? MOVE_WORD_LEFT : MOVE_LEFT;
    case KEY_RIGHT:     return key.ctrl ? MOVE_WORD_RIGHT : MOVE_RIGHT;
    case KEY_UP:        return MOVE_UP;
    case KEY_DOWN:      return MOVE_DOWN;
    case KEY_HOME:      return key.ctrl ? MOVE_TEXT_START : MOVE_LINE_START;
    case KEY_END:       return key.ctrl ? MOVE_TEXT_END : MOVE_LINE_END;
    case KEY_PAGE_UP:   return MOVE_PAGE_UP;
    case KEY_PAGE_DOWN: return MOVE_PAGE_DOWN;
    }
    return -1;
}

static int handle_shortcut(App *app, Key key)
{
    Editor *ed = &app->editor;
    switch (key.ch)
    {
    case 'S': save(app, key.shift); break;
    case 'O': open_file(app); break;
    case 'N': new_file(app); break;
    case 'Q': app->running = !may_leave(app); break;
    case 'Z': if (!editor_undo(ed)) strcpy(app->message, "Geri alınacak bir şey yok"); break;
    case 'Y': if (!editor_redo(ed)) strcpy(app->message, "Yinelenecek bir şey yok"); break;
    case 'A': editor_select_all(ed); break;
    case 'C': copy(app); break;
    case 'X': return copy(app) ? editor_backspace(ed, 0) : 1;
    case 'V': return paste(app);
    case 'F': find(app); break;
    case 'G': find_next(app, key.shift ? -1 : 1); break;
    case 'H': replace(app); break;
    }
    return 1;
}

static void handle_key(App *app, Key key)
{
    Editor *ed = &app->editor;
    char bytes[4];
    int ok = 1, move = move_for(key);

    app->message[0] = '\0';
    if (move >= 0)
    {
        editor_move(ed, (Move)move, key.shift);
        return;
    }
    switch (key.code)
    {
    case KEY_CHAR:      ok = editor_type(ed, bytes, utf8_encode(key.ch, bytes)); break;
    case KEY_ENTER:     ok = editor_type(ed, "\n", 1); break;
    case KEY_TAB:       ok = editor_type(ed, "\t", 1); break;
    case KEY_BACKSPACE: ok = editor_backspace(ed, key.ctrl); break;
    case KEY_DELETE:    ok = editor_delete(ed, key.ctrl); break;
    case KEY_CTRL:      ok = handle_shortcut(app, key); break;
    case KEY_F3:        find_next(app, key.shift ? -1 : 1); break;
    case KEY_ESC:
        ed->query[0] = '\0';
        ed->anchor = -1;
        break;
    case KEY_F1:
        do
            screen_help(&app->screen);
        while (console_read_key().code == KEY_RESIZE);
        break;
    }
    if (!ok)
        strcpy(app->message, "Bellek yetmedi, işlem yapılmadı");
}

/* Komut satırında verilen dosya: notdefteri.exe notlar.txt */
static void open_from_command_line(App *app)
{
    int count;
    wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args)
        return;
    char path[PATH_SIZE];
    if (count > 1 && WideCharToMultiByte(CP_UTF8, 0, args[1], -1, path, sizeof path, NULL, NULL))
    {
        if (file_exists(path))
            open_path(app, path);
        else
        {
            strcpy(app->path, path);
            strcpy(app->message, "Yeni dosya, kaydedince oluşacak");
        }
    }
    LocalFree(args);
}

int main(void)
{
    static App app;
    app.format = NEW_FILE;
    app.running = 1;

    if (!editor_init(&app.editor) || !screen_init(&app.screen))
    {
        fputs("Bellek yetmedi.\n", stderr);
        return 1;
    }
    if (!console_init())
    {
        fputs("Bu program bir Windows 10 ya da 11 konsolunda calisir.\n", stderr);
        return 1;
    }

    open_from_command_line(&app);
    while (app.running)
    {
        if (!console_key_waiting()) /* hızlı yazarken ya da yapıştırırken her harfte çizme */
            draw(&app, NULL);
        Key key = console_read_key();
        if (key.code != KEY_RESIZE)
            handle_key(&app, key);
    }

    console_restore();
    screen_free(&app.screen);
    editor_free(&app.editor);
    return 0;
}
