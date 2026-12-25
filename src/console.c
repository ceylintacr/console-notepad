#include <windows.h>

#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "utf8.h"

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

static HANDLE in, out;
static DWORD old_in_mode, old_out_mode;
static UINT old_code_page;
static int ready;

int console_init(void)
{
    in = GetStdHandle(STD_INPUT_HANDLE);
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleMode(in, &old_in_mode) || !GetConsoleMode(out, &old_out_mode))
        return 0;
    if (!SetConsoleMode(out, old_out_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
        return 0;

    /* Ctrl+C programı kapatmasın, kopyalasın; fareyle seçim ekranı dondurmasın */
    SetConsoleMode(in, ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT);
    old_code_page = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    ready = 1;
    console_write("\x1b[?1049h", 8); /* ayrı ekran: çıkınca terminaldeki eski yazılar geri gelir */
    return 1;
}

void console_restore(void)
{
    if (!ready)
        return;
    console_write("\x1b[0m\x1b[?25h\x1b[?1049l", 18);
    SetConsoleOutputCP(old_code_page);
    SetConsoleMode(out, old_out_mode);
    SetConsoleMode(in, old_in_mode);
    ready = 0;
}

void console_size(int *width, int *height)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    *width = 80;
    *height = 25;
    if (GetConsoleScreenBufferInfo(out, &info))
    {
        *width = info.srWindow.Right - info.srWindow.Left + 1;
        *height = info.srWindow.Bottom - info.srWindow.Top + 1;
    }
}

void console_write(const char *text, int length)
{
    while (length > 0)
    {
        DWORD written = 0;
        if (!WriteFile(out, text, (DWORD)length, &written, NULL) || written == 0)
            return;
        text += written;
        length -= (int)written;
    }
}

int console_key_waiting(void)
{
    INPUT_RECORD records[32];
    DWORD count = 0;
    if (!PeekConsoleInputW(in, records, 32, &count))
        return 0;
    for (DWORD i = 0; i < count; i++)
        if (records[i].EventType == KEY_EVENT && records[i].Event.KeyEvent.bKeyDown)
            return 1;
    return 0;
}

static int special_key(WORD vk)
{
    switch (vk)
    {
    case VK_RETURN: return KEY_ENTER;
    case VK_ESCAPE: return KEY_ESC;
    case VK_TAB:    return KEY_TAB;
    case VK_BACK:   return KEY_BACKSPACE;
    case VK_DELETE: return KEY_DELETE;
    case VK_LEFT:   return KEY_LEFT;
    case VK_RIGHT:  return KEY_RIGHT;
    case VK_UP:     return KEY_UP;
    case VK_DOWN:   return KEY_DOWN;
    case VK_HOME:   return KEY_HOME;
    case VK_END:    return KEY_END;
    case VK_PRIOR:  return KEY_PAGE_UP;
    case VK_NEXT:   return KEY_PAGE_DOWN;
    case VK_F1:     return KEY_F1;
    case VK_F3:     return KEY_F3;
    }
    return KEY_NONE;
}

Key console_read_key(void)
{
    static wchar_t high; /* emojiler iki parça halinde gelir */
    for (;;)
    {
        INPUT_RECORD record;
        DWORD count;
        Key key = {KEY_NONE, 0, 0, 0};

        if (!ReadConsoleInputW(in, &record, 1, &count) || count == 0)
        {
            Sleep(10);
            continue;
        }
        if (record.EventType == WINDOW_BUFFER_SIZE_EVENT)
        {
            key.code = KEY_RESIZE;
            return key;
        }
        if (record.EventType != KEY_EVENT || !record.Event.KeyEvent.bKeyDown)
            continue;

        KEY_EVENT_RECORD e = record.Event.KeyEvent;
        wchar_t c = e.uChar.UnicodeChar;
        int alt_gr = (e.dwControlKeyState & RIGHT_ALT_PRESSED) != 0; /* AltGr, Ctrl de basılıymış gibi görünür */
        key.ctrl = !alt_gr && (e.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
        key.shift = (e.dwControlKeyState & SHIFT_PRESSED) != 0;

        key.code = special_key(e.wVirtualKeyCode);
        if (key.code == KEY_NONE && e.wVirtualKeyCode == 0) /* yapıştırılan metinde tuş kodu olmayabilir */
            key.code = c == '\r' || c == '\n' ? KEY_ENTER : c == '\t' ? KEY_TAB : KEY_NONE;
        if (key.code != KEY_NONE)
            return key;

        if (key.ctrl)
        {
            if (e.wVirtualKeyCode < 'A' || e.wVirtualKeyCode > 'Z')
                continue;
            key.code = KEY_CTRL;
            key.ch = e.wVirtualKeyCode;
            return key;
        }
        if (c >= 0xD800 && c <= 0xDBFF)
        {
            high = c;
            continue;
        }
        if (c < 32 || c == 127)
            continue;
        key.code = KEY_CHAR;
        key.ch = c;
        if (c >= 0xDC00 && c <= 0xDFFF)
        {
            if (!high)
                continue;
            key.ch = 0x10000 + (((unsigned)high - 0xD800) << 10) + ((unsigned)c - 0xDC00);
        }
        high = 0;
        return key;
    }
}

/* ---------- pano ---------- */

static int open_clipboard(void)
{
    for (int i = 0; i < 10; i++) /* başka bir program o an kullanıyor olabilir */
    {
        if (OpenClipboard(NULL))
            return 1;
        Sleep(10);
    }
    return 0;
}

int clipboard_set(const char *text, int length)
{
    int lines = 0, n = 0;
    for (int i = 0; i < length; i++)
        lines += text[i] == '\n';

    char *crlf = malloc((size_t)length + (size_t)lines + 1);
    if (!crlf)
        return 0;
    for (int i = 0; i < length; i++)
    {
        if (text[i] == '\n')
            crlf[n++] = '\r';
        crlf[n++] = text[i];
    }
    crlf[n++] = '\0';

    int size = MultiByteToWideChar(CP_UTF8, 0, crlf, n, NULL, 0), ok = 0;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (size_t)size * sizeof(wchar_t));
    if (memory)
    {
        MultiByteToWideChar(CP_UTF8, 0, crlf, n, GlobalLock(memory), size);
        GlobalUnlock(memory);
        if (open_clipboard())
        {
            EmptyClipboard();
            ok = SetClipboardData(CF_UNICODETEXT, memory) != NULL;
            CloseClipboard();
        }
        if (!ok)
            GlobalFree(memory);
    }
    free(crlf);
    return ok;
}

char *clipboard_get(int *length)
{
    char *text = NULL;
    if (!open_clipboard())
        return NULL;
    HANDLE memory = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *wide = memory ? GlobalLock(memory) : NULL;
    if (wide)
    {
        int size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL), n = 0;
        text = malloc((size_t)size + 1);
        if (text && size > 0)
        {
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, size, NULL, NULL);
            for (int i = 0; i < size - 1; i++)
                if (!(text[i] == '\r' && text[i + 1] == '\n'))
                    text[n++] = text[i] == '\r' ? '\n' : text[i];
        }
        *length = n;
        GlobalUnlock(memory);
    }
    CloseClipboard();
    return text;
}
