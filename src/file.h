#ifndef FILE_H
#define FILE_H

#include "editor.h"

#define PATH_SIZE 1024

typedef enum
{
    FILE_OK,
    FILE_CONVERTED,   /* UTF-8 değildi, eski Türkçe Windows kodlamasından çevrildi */
    FILE_NOT_FOUND,
    FILE_NOT_TEXT,
    FILE_TOO_BIG,
    FILE_ERROR
} FileResult;

/* Dosyanın baştaki hali: kaydederken aynısı korunur */
typedef struct FileFormat
{
    int crlf;
    int bom;
} FileFormat;

/* Yollar UTF-8'dir, adında Türkçe harf olan dosyalar da açılır. */
FileResult file_open(Editor *ed, const char *path, FileFormat *format);
int file_save(const Editor *ed, const char *path, const FileFormat *format);
int file_exists(const char *path);

#endif
