#ifndef SCREEN_H
#define SCREEN_H

#include "editor.h"

/* Ekranın tamamı önce bellekte hazırlanır, sonra tek seferde yazılır; bu yüzden titremez. */
typedef struct Screen
{
    Buffer frame;
    int width;
    int height;
} Screen;

#define PROMPT_TEXT 1200

/* Alt satırdaki soru: "Ara: keli|" */
typedef struct Prompt
{
    const char *label;
    const char *value;
} Prompt;

int screen_init(Screen *screen);
void screen_free(Screen *screen);

/* file: dosya adı. message: durum satırındaki bilgi, yoksa NULL. prompt: soru yoksa NULL. */
void screen_editor(Screen *screen, Editor *ed, const char *file, const char *message, const Prompt *prompt);
/* names[i] klasörse is_dir[i] = 1 */
void screen_list(Screen *screen, const char *title, const char *path, const char *const *names,
                 const char *is_dir, int count, int selected, const char *keys);
void screen_help(Screen *screen);

#endif
