#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "file_browser.h"

#define SAVE_HERE "[ Bu klasöre kaydet ]"

typedef struct Item
{
    char *name;
    wchar_t *sort_name;
    int is_dir;
} Item;

typedef struct List
{
    Item *items;
    int count;
    int capacity;
} List;

static void list_free(List *list)
{
    for (int i = 0; i < list->count; i++)
    {
        free(list->items[i].name);
        free(list->items[i].sort_name);
    }
    free(list->items);
    memset(list, 0, sizeof *list);
}

static int list_add(List *list, const wchar_t *name, int is_dir)
{
    if (list->count == list->capacity)
    {
        int capacity = list->capacity ? list->capacity * 2 : 64;
        Item *items = realloc(list->items, (size_t)capacity * sizeof *items);
        if (!items)
            return 0;
        list->items = items;
        list->capacity = capacity;
    }
    int size = WideCharToMultiByte(CP_UTF8, 0, name, -1, NULL, 0, NULL, NULL);
    Item item = {malloc((size_t)size), _wcsdup(name), is_dir};
    if (!item.name || !item.sort_name)
    {
        free(item.name);
        free(item.sort_name);
        return 0;
    }
    WideCharToMultiByte(CP_UTF8, 0, name, -1, item.name, size, NULL, NULL);
    list->items[list->count++] = item;
    return 1;
}

/* önce klasörler, sonra Türkçe alfabeye göre */
static int compare(const void *a, const void *b)
{
    const Item *x = a, *y = b;
    if (x->is_dir != y->is_dir)
        return y->is_dir - x->is_dir;
    return CompareStringW(MAKELCID(MAKELANGID(LANG_TURKISH, SUBLANG_DEFAULT), SORT_DEFAULT), NORM_IGNORECASE,
                          x->sort_name, -1, y->sort_name, -1) - CSTR_EQUAL;
}

/* folder boşsa sürücüleri listeler */
static int list_folder(List *list, const char *folder, int folders_only)
{
    if (!folder[0])
    {
        DWORD drives = GetLogicalDrives();
        for (int i = 0; i < 26; i++)
        {
            wchar_t name[3] = {(wchar_t)(L'A' + i), L':', 0};
            if (drives & (1u << i))
                list_add(list, name, 1);
        }
        return 1;
    }

    char pattern[PATH_SIZE];
    wchar_t wide[PATH_SIZE];
    WIN32_FIND_DATAW found;
    if (!path_join(folder, "*", pattern) || !MultiByteToWideChar(CP_UTF8, 0, pattern, -1, wide, PATH_SIZE))
        return 0;
    HANDLE search = FindFirstFileW(wide, &found);
    if (search == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    do
    {
        int is_dir = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0 ||
            (found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) || (folders_only && !is_dir))
            continue;
        if (!list_add(list, found.cFileName, is_dir))
            break;
    } while (FindNextFileW(search, &found));
    FindClose(search);
    if (list->count > 1)
        qsort(list->items, (size_t)list->count, sizeof *list->items, compare);
    return 1;
}

int path_join(const char *folder, const char *name, char out[PATH_SIZE])
{
    size_t n = strlen(folder);
    const char *slash = n && folder[n - 1] != '\\' && folder[n - 1] != '/' ? "\\" : "";
    int size = snprintf(out, PATH_SIZE, "%s%s%s", folder, slash, name);
    return size > 0 && size < PATH_SIZE;
}

/* bir üst klasör; sürücünün kökündeyse boş yol, yani sürücü listesi */
static void go_up(char *folder)
{
    size_t n = strlen(folder);
    while (n && (folder[n - 1] == '\\' || folder[n - 1] == '/'))
        n--;
    while (n && folder[n - 1] != '\\' && folder[n - 1] != '/')
        n--;
    folder[n] = '\0';
    if (n > 3)
        folder[n - 1] = '\0';
}

void path_folder(const char *path, char out[PATH_SIZE])
{
    wchar_t wide[PATH_SIZE], full[PATH_SIZE];
    out[0] = '\0';
    if (!MultiByteToWideChar(CP_UTF8, 0, path[0] ? path : ".\\-", -1, wide, PATH_SIZE))
        return;
    DWORD n = GetFullPathNameW(wide, PATH_SIZE, full, NULL);
    if (n == 0 || n >= PATH_SIZE || !WideCharToMultiByte(CP_UTF8, 0, full, -1, out, PATH_SIZE, NULL, NULL))
    {
        out[0] = '\0';
        return;
    }
    go_up(out);
}

static int browse(Screen *screen, const char *start_dir, char out[PATH_SIZE], int folders_only)
{
    char folder[PATH_SIZE];
    snprintf(folder, sizeof folder, "%s", start_dir);

    for (;;)
    {
        List list = {0};
        int readable = list_folder(&list, folder, folders_only);
        int extra = folders_only && folder[0] ? 1 : 0; /* en üstteki "Bu klasöre kaydet" satırı */
        int count = list.count + extra, selected = 0, moved = 0;

        const char **names = malloc((size_t)(count + 1) * sizeof *names);
        char *is_dir = calloc((size_t)count + 1, 1);
        if (!names || !is_dir)
        {
            free(names);
            free(is_dir);
            list_free(&list);
            return 0;
        }
        if (extra)
            names[0] = SAVE_HERE;
        for (int i = 0; i < list.count; i++)
        {
            names[i + extra] = list.items[i].name;
            is_dir[i + extra] = (char)list.items[i].is_dir;
        }

        int result = -1;
        while (result < 0 && !moved)
        {
            const char *path = !readable ? "Bu klasör okunamıyor" : folder[0] ? folder : "Sürücüler";
            screen_list(screen, folders_only ? "Nereye kaydedilsin?" : "Dosya aç", path, names, is_dir, count,
                        selected, "↑↓|Seç|Enter|Aç|Backspace|Üst klasör|Esc|Vazgeç");
            Key key = console_read_key();
            switch (key.code)
            {
            case KEY_ESC:       result = 0; break;
            case KEY_UP:        selected = selected > 0 ? selected - 1 : count - 1; break;
            case KEY_DOWN:      selected = selected + 1 < count ? selected + 1 : 0; break;
            case KEY_PAGE_UP:   selected -= 10; break;
            case KEY_PAGE_DOWN: selected += 10; break;
            case KEY_HOME:      selected = 0; break;
            case KEY_END:       selected = count - 1; break;
            case KEY_BACKSPACE:
            case KEY_LEFT:
                go_up(folder);
                moved = 1;
                break;
            case KEY_ENTER:
                if (count == 0)
                    break;
                if (extra && selected == 0)
                {
                    snprintf(out, PATH_SIZE, "%s", folder);
                    result = 1;
                }
                else if (is_dir[selected])
                {
                    char next[PATH_SIZE];
                    if (path_join(folder, names[selected], next))
                    {
                        snprintf(folder, sizeof folder, "%s%s", next, strlen(next) == 2 ? "\\" : "");
                        moved = 1;
                    }
                }
                else
                    result = path_join(folder, names[selected], out);
                break;
            }
            if (selected >= count)
                selected = count - 1;
            if (selected < 0)
                selected = 0;
        }
        free(names);
        free(is_dir);
        list_free(&list);
        if (result >= 0)
            return result;
    }
}

int file_browser_open(Screen *screen, const char *start_dir, char out[PATH_SIZE])
{
    return browse(screen, start_dir, out, 0);
}

int file_browser_folder(Screen *screen, const char *start_dir, char out[PATH_SIZE])
{
    return browse(screen, start_dir, out, 1);
}
