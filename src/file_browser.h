#ifndef FILE_BROWSER_H
#define FILE_BROWSER_H

#include "file.h"
#include "screen.h"

/* Klasörlerde gezdirir. Aç modunda dosya, kaydet modunda klasör yolu döner. Vazgeçilirse 0. */
int file_browser_open(Screen *screen, const char *start_dir, char out[PATH_SIZE]);
int file_browser_folder(Screen *screen, const char *start_dir, char out[PATH_SIZE]);

/* "C:\Notlar\a.txt" -> "C:\Notlar". Yol boşsa çalışılan klasör. */
void path_folder(const char *path, char out[PATH_SIZE]);
int path_join(const char *folder, const char *name, char out[PATH_SIZE]);

#endif
