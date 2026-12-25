#include <stdio.h>
#include <string.h>

#include "console.h"
#include "cursor.h"
#include "screen.h"
#include "utf8.h"

/* Renkler: yazı;zemin */
#define C_TEXT      "\x1b[0;38;2;236;229;238;48;2;38;35;48m"
#define C_CURRENT   "\x1b[0;38;2;236;229;238;48;2;50;46;63m"
#define C_NUMBER    "\x1b[0;38;2;150;142;168;48;2;38;35;48m"
#define C_NUMBER_ON "\x1b[0;38;2;242;196;208;48;2;50;46;63m"
#define C_SELECTED  "\x1b[0;38;2;38;35;48;48;2;242;196;208m"
#define C_MATCH     "\x1b[0;38;2;38;35;48;48;2;190;216;196m"
#define C_TITLE     "\x1b[0;1;38;2;48;40;56;48;2;232;205;218m"
#define C_STATUS    "\x1b[0;38;2;218;208;226;48;2;68;62;84m"
#define C_PROMPT    "\x1b[0;1;38;2;48;40;56;48;2;190;216;196m"
#define C_KEY       "\x1b[0;1;38;2;190;216;196;48;2;38;35;48m"
#define C_FOLDER    "\x1b[0;1;38;2;190;216;196;48;2;38;35;48m"
#define C_DIM       "\x1b[0;38;2;176;167;192;48;2;38;35;48m"

#define KEY_HINTS "^S|Kaydet|^O|Aç|^N|Yeni|^F|Ara|^H|Değiştir|^Z|Geri al|^Q|Çık|F1|Yardım"

int screen_init(Screen *screen)
{
    screen->width = screen->height = 0;
    return buffer_init(&screen->frame);
}

void screen_free(Screen *screen)
{
    buffer_free(&screen->frame);
}

/* ---------- yazma yardımcıları ---------- */

static void raw(Screen *s, const char *text)
{
    buffer_replace(&s->frame, s->frame.length, 0, text, (int)strlen(text));
}

static void go(Screen *s, int row, int column)
{
    char code[32];
    snprintf(code, sizeof code, "\x1b[%d;%dH", row + 1, column + 1);
    raw(s, code);
}

/* text'i x sütunundan başlayıp sağ kenarı aşmadan yazar, geldiği sütunu döndürür */
static int put(Screen *s, int x, const char *text)
{
    int length = (int)strlen(text);
    for (int i = 0; i < length;)
    {
        int next;
        unsigned cp = utf8_decode(text, length, i, &next);
        int width = utf8_width(cp);
        if (x + width > s->width)
            break;
        if (cp >= 32 && cp != 127)
        {
            buffer_replace(&s->frame, s->frame.length, 0, text + i, next - i);
            x += width;
        }
        i = next;
    }
    return x;
}

static void fill(Screen *s, int x, int until)
{
    for (; x < until; x++)
        raw(s, " ");
}

static int text_width(const char *text)
{
    int width = 0, length = (int)strlen(text);
    for (int i = 0; i < length;)
        width += utf8_width(utf8_decode(text, length, i, &i));
    return width;
}

/* sığmıyorsa sonunu gösterir: dosya yolunda asıl bilgi sondadır */
static const char *tail_of(const char *text, int width)
{
    int length = (int)strlen(text);
    while (*text && text_width(text) > width)
    {
        int next = utf8_next(text, length, 0);
        text += next;
        length -= next;
    }
    return text;
}

static void begin(Screen *s)
{
    int width, height;
    console_size(&width, &height);
    s->frame.length = 0;
    raw(s, "\x1b[?25l"); /* çizerken imleç gezinmesin */
    if (width != s->width || height != s->height)
        raw(s, C_TEXT "\x1b[2J");
    s->width = width;
    s->height = height;
}

static void end(Screen *s, int row, int column)
{
    if (row >= 0)
    {
        go(s, row, column);
        raw(s, "\x1b[?25h");
    }
    console_write(s->frame.data, s->frame.length);
}

/* solda left, sağda right olan dolu satır; dar ekranda sağdaki yazılmaz */
static void bar(Screen *s, int row, const char *color, const char *left, const char *right)
{
    go(s, row, 0);
    raw(s, color);
    int x = put(s, 0, left);
    int start = s->width - text_width(right);
    if (*right && start > x)
    {
        fill(s, x, start);
        x = put(s, start, right);
    }
    fill(s, x, s->width);
}

/* "tuş|açıklama|tuş|açıklama": yalnızca tamamı sığanlar yazılır */
static void hints(Screen *s, int row, const char *text)
{
    char part[2][48];
    int x = 1;
    go(s, row, 0);
    raw(s, C_DIM " ");
    while (*text)
    {
        for (int i = 0; i < 2; i++)
        {
            size_t n = strcspn(text, "|");
            snprintf(part[i], sizeof part[i], "%.*s", (int)n, text);
            text += n + (text[n] == '|');
        }
        if (x + text_width(part[0]) + text_width(part[1]) + 1 > s->width)
            break;
        raw(s, C_KEY);
        x = put(s, x, part[0]);
        raw(s, C_DIM " ");
        x = put(s, x + 1, part[1]);
        int gap = x + 3 < s->width ? x + 3 : s->width;
        fill(s, x, gap);
        x = gap;
    }
    raw(s, C_DIM);
    fill(s, x, s->width);
}

/* ---------- metin ---------- */

static int digits(int n)
{
    int count = 1;
    while (n >= 10)
    {
        n /= 10;
        count++;
    }
    return count;
}

/* index'ten başlayan satırı çizer, sonraki satırın başını döndürür */
static int draw_line(Screen *s, const Editor *ed, int index, int gutter, int current)
{
    const Buffer *buf = &ed->buffer;
    const char *base = current ? C_CURRENT : C_TEXT, *color = base;
    int start, stop, match_end = -1, column = 0, x = gutter;
    editor_selection(ed, &start, &stop);

    raw(s, base);
    while (index < buf->length && buf->data[index] != '\n')
    {
        int next;
        unsigned cp = utf8_decode(buf->data, buf->length, index, &next);
        int after = cursor_advance(cp, column);
        if (index >= match_end)
            match_end = editor_match(ed, index);

        if (column >= ed->left_column && gutter + after - ed->left_column <= s->width)
        {
            const char *wanted = index >= start && index < stop ? C_SELECTED : index < match_end ? C_MATCH : base;
            if (wanted != color)
                raw(s, color = wanted);
            if (cp == '\t')
                fill(s, 0, after - column);
            else if (cp < 32 || cp == 127 || cp == 0xFFFD)
                raw(s, "\xC2\xB7"); /* görünmeyen karakter yerine nokta */
            else
                buffer_replace(&s->frame, s->frame.length, 0, buf->data + index, next - index);
            x = gutter + after - ed->left_column;
        }
        else if (after > ed->left_column && column < ed->left_column)
        {
            fill(s, x, gutter + after - ed->left_column); /* sol kenarda yarım kalan sekme */
            x = gutter + after - ed->left_column;
        }
        column = after;
        index = next;
    }
    if (index >= start && index < stop && x < s->width) /* seçime giren satır sonu görünsün */
    {
        raw(s, C_SELECTED " ");
        x++;
    }
    raw(s, base);
    fill(s, x, s->width);
    return index + 1;
}

void screen_editor(Screen *s, Editor *ed, const char *file, const char *message, const Prompt *prompt)
{
    const Buffer *buf = &ed->buffer;
    char left[PROMPT_TEXT], right[96];
    begin(s);

    int rows = s->height > 4 ? s->height - 3 : 1;
    int line = cursor_line(buf, ed->cursor), column = cursor_column(buf, ed->cursor);
    int line_count = line + 1;
    for (int i = ed->cursor; i < buf->length; i++)
        line_count += buf->data[i] == '\n';
    int gutter = (digits(line_count) > 3 ? digits(line_count) : 3) + 3;
    int columns = s->width - gutter > 1 ? s->width - gutter : 1;

    /* imleç hep görünür kalsın */
    ed->page = rows;
    if (line < ed->top_line)
        ed->top_line = line;
    if (line >= ed->top_line + rows)
        ed->top_line = line - rows + 1;
    if (ed->top_line > line_count - 1)
        ed->top_line = line_count - 1;
    if (column < ed->left_column)
        ed->left_column = column > 8 ? column - 8 : 0;
    if (column >= ed->left_column + columns)
        ed->left_column = column - columns + 1;

    snprintf(right, sizeof right, "%s ", editor_modified(ed) ? "● kaydedilmedi" : "kayıtlı");
    snprintf(left, sizeof left, " %s", tail_of(file, s->width - 18 > 8 ? s->width - 18 : 8));
    bar(s, 0, C_TITLE, left, right);

    int index = cursor_line_index(buf, ed->top_line);
    for (int row = 0; row < rows; row++)
    {
        int number = ed->top_line + row;
        go(s, row + 1, 0);
        if (number < line_count)
        {
            char label[32];
            snprintf(label, sizeof label, "%*d  ", gutter - 2, number + 1);
            raw(s, number == line ? C_NUMBER_ON : C_NUMBER);
            put(s, 0, label);
            index = draw_line(s, ed, index, gutter, number == line);
        }
        else
        {
            raw(s, C_TEXT);
            fill(s, 0, s->width);
        }
    }

    int cursor_row = 1 + line - ed->top_line, cursor_column_on_screen = gutter + column - ed->left_column;
    if (prompt)
    {
        int room = s->width - text_width(prompt->label) - 4;
        snprintf(left, sizeof left, " %s %s", prompt->label, tail_of(prompt->value, room > 1 ? room : 1));
        bar(s, s->height - 2, C_PROMPT, left, message ? message : "");
        cursor_row = s->height - 2;
        cursor_column_on_screen = text_width(left);
        if (cursor_column_on_screen >= s->width)
            cursor_column_on_screen = s->width - 1;
    }
    else
    {
        int start, stop, selected = 0;
        editor_selection(ed, &start, &stop);
        for (int i = start; i < stop; i = utf8_next(buf->data, buf->length, i))
            selected++;
        snprintf(left, sizeof left, " %s", message ? message : "");
        if (!message && selected)
            snprintf(left, sizeof left, " %d karakter seçili", selected);
        snprintf(right, sizeof right, "Satır %d/%d  Sütun %d ", line + 1, line_count, column + 1);
        bar(s, s->height - 2, C_STATUS, left, right);
    }
    hints(s, s->height - 1, KEY_HINTS);
    end(s, cursor_row, cursor_column_on_screen);
}

/* ---------- dosya listesi ve yardım ---------- */

void screen_list(Screen *s, const char *title, const char *path, const char *const *names,
                 const char *is_dir, int count, int selected, const char *keys)
{
    char line[PROMPT_TEXT];
    begin(s);
    int rows = s->height > 4 ? s->height - 3 : 1;
    int top = selected - rows / 2;
    if (top > count - rows)
        top = count - rows;
    if (top < 0)
        top = 0;

    snprintf(line, sizeof line, " %s", title);
    bar(s, 0, C_TITLE, line, "");
    for (int row = 0; row < rows; row++)
    {
        int i = top + row;
        if (i < count)
            snprintf(line, sizeof line, "  %s%s", names[i], is_dir[i] ? "\\" : "");
        else
            snprintf(line, sizeof line, "%s", count == 0 && row == 0 ? "  Bu klasör boş" : "");
        bar(s, row + 1, i < count && i == selected ? C_SELECTED : i < count && is_dir[i] ? C_FOLDER : C_TEXT, line, "");
    }
    snprintf(line, sizeof line, " %s", tail_of(path, s->width - 2 > 1 ? s->width - 2 : 1));
    bar(s, s->height - 2, C_STATUS, line, "");
    hints(s, s->height - 1, keys);
    end(s, -1, 0);
}

void screen_help(Screen *s)
{
    static const char *const rows[][2] = {
        {"Ctrl+S / Ctrl+Shift+S", "Kaydet / farklı kaydet"},
        {"Ctrl+O / Ctrl+N", "Dosya aç / yeni dosya"},
        {"Ctrl+Z / Ctrl+Y", "Geri al / yinele"},
        {"Ctrl+C / Ctrl+X / Ctrl+V", "Kopyala / kes / yapıştır"},
        {"Ctrl+A", "Hepsini seç"},
        {"Ctrl+F", "Ara"},
        {"F3 / Shift+F3", "Sonraki / önceki eşleşme"},
        {"Ctrl+H", "Hepsini değiştir"},
        {"Shift + yön tuşları", "Seç"},
        {"Ctrl + sol / sağ", "Kelime kelime git"},
        {"Ctrl+Backspace / Ctrl+Delete", "Kelime sil"},
        {"Home / End", "Satırın başı / sonu"},
        {"Ctrl+Home / Ctrl+End", "Metnin başı / sonu"},
        {"Esc", "Aramayı ve seçimi kapat"},
        {"Ctrl+Q", "Çık"},
    };
    int count = (int)(sizeof rows / sizeof rows[0]);
    begin(s);
    bar(s, 0, C_TITLE, " Kısayollar", "");
    for (int row = 0; row < s->height - 2; row++)
    {
        go(s, row + 1, 0);
        raw(s, C_KEY);
        int x = 0;
        if (row < count)
        {
            x = put(s, 0, "  ");
            x = put(s, x, rows[row][0]);
            raw(s, C_TEXT);
            fill(s, x, 34 < s->width ? 34 : s->width);
            x = x > 34 ? x : 34 < s->width ? 34 : s->width;
            x = put(s, x, rows[row][1]);
        }
        raw(s, C_TEXT);
        fill(s, x, s->width);
    }
    hints(s, s->height - 1, "Herhangi bir tuş|Geri dön");
    end(s, -1, 0);
}
