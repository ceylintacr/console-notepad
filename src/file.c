#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "utf8.h"

#define MAX_FILE (64 * 1024 * 1024)
#define TURKISH_ANSI 1254

static int widen(const char *path, wchar_t *out)
{
    return MultiByteToWideChar(CP_UTF8, 0, path, -1, out, PATH_SIZE) > 0;
}

static char *from_turkish_ansi(const char *data, int *length)
{
    int wide_length = MultiByteToWideChar(TURKISH_ANSI, 0, data, *length, NULL, 0);
    wchar_t *wide = malloc((size_t)wide_length * sizeof *wide);
    if (!wide)
        return NULL;
    MultiByteToWideChar(TURKISH_ANSI, 0, data, *length, wide, wide_length);

    int size = WideCharToMultiByte(CP_UTF8, 0, wide, wide_length, NULL, 0, NULL, NULL);
    char *out = malloc((size_t)size + 1);
    if (out)
    {
        WideCharToMultiByte(CP_UTF8, 0, wide, wide_length, out, size, NULL, NULL);
        *length = size;
    }
    free(wide);
    return out;
}

FileResult file_open(Editor *ed, const char *path, FileFormat *format)
{
    wchar_t wide[PATH_SIZE];
    if (!widen(path, wide))
        return FILE_NOT_FOUND;
    FILE *fp = _wfopen(wide, L"rb");
    if (!fp)
        return FILE_NOT_FOUND;

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    rewind(fp);
    if (size < 0 || size > MAX_FILE)
    {
        fclose(fp);
        return size < 0 ? FILE_ERROR : FILE_TOO_BIG;
    }

    char *data = malloc((size_t)size + 1);
    int complete = data && fread(data, 1, (size_t)size, fp) == (size_t)size;
    fclose(fp);

    FileResult result = complete ? FILE_OK : FILE_ERROR;
    int length = (int)size, start = 0;
    if (complete && memchr(data, '\0', (size_t)length))
        result = FILE_NOT_TEXT;
    if (result == FILE_OK && !utf8_valid(data, length))
    {
        char *converted = from_turkish_ansi(data, &length);
        free(data);
        data = converted;
        result = converted ? FILE_CONVERTED : FILE_ERROR;
    }
    if (result > FILE_CONVERTED)
    {
        free(data);
        return result;
    }

    FileFormat found = {0, 0};
    if (length >= 3 && memcmp(data, "\xEF\xBB\xBF", 3) == 0)
    {
        found.bom = 1;
        start = 3;
    }
    int n = 0;
    for (int i = start; i < length; i++) /* bellekte satır sonu her zaman '\n' */
    {
        if (data[i] == '\r' && i + 1 < length && data[i + 1] == '\n')
            found.crlf = 1;
        else
            data[n++] = data[i];
    }

    if (!editor_set_text(ed, data, n))
        result = FILE_ERROR;
    else
        *format = found;
    free(data);
    return result;
}

/* Önce yanına geçici dosya yazılır, tamamlanınca asıl dosyanın yerine geçer.
   Yazma yarıda kalırsa eski dosya olduğu gibi durur. */
int file_save(const Editor *ed, const char *path, const FileFormat *format)
{
    wchar_t wide[PATH_SIZE], temp[PATH_SIZE + 8];
    if (!widen(path, wide))
        return 0;
    wcscpy(temp, wide);
    wcscat(temp, L".tmp~");

    FILE *fp = _wfopen(temp, L"wb");
    if (!fp)
        return 0;
    int ok = !format->bom || fwrite("\xEF\xBB\xBF", 1, 3, fp) == 3;
    const char *data = ed->buffer.data;
    for (int i = 0; ok && i < ed->buffer.length;)
    {
        const char *newline = memchr(data + i, '\n', (size_t)(ed->buffer.length - i));
        size_t n = newline ? (size_t)(newline - data - i) : (size_t)(ed->buffer.length - i);
        ok = fwrite(data + i, 1, n, fp) == n;
        i += (int)n;
        if (ok && newline)
        {
            ok = fputs(format->crlf ? "\r\n" : "\n", fp) >= 0;
            i++;
        }
    }
    if (fclose(fp) != 0)
        ok = 0;
    if (ok)
        ok = MoveFileExW(temp, wide, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok)
        DeleteFileW(temp);
    return ok;
}

int file_exists(const char *path)
{
    wchar_t wide[PATH_SIZE];
    return widen(path, wide) && GetFileAttributesW(wide) != INVALID_FILE_ATTRIBUTES;
}
