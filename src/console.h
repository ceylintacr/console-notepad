#ifndef CONSOLE_H
#define CONSOLE_H

/* Windows konsoluyla konuşan tek yer: tuş okuma, ekrana yazma, pano. */

enum
{
    KEY_NONE,
    KEY_CHAR,   /* yazılan harf, Key.ch içinde */
    KEY_CTRL,   /* Ctrl + harf, Key.ch içinde büyük harf olarak */
    KEY_ENTER, KEY_ESC, KEY_TAB, KEY_BACKSPACE, KEY_DELETE,
    KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN,
    KEY_HOME, KEY_END, KEY_PAGE_UP, KEY_PAGE_DOWN,
    KEY_F1, KEY_F3,
    KEY_RESIZE
};

typedef struct Key
{
    int code;
    unsigned ch;
    int ctrl;
    int shift;
} Key;

int console_init(void);
void console_restore(void);          /* konsolu programdan önceki haline döndürür */
void console_size(int *width, int *height);
void console_write(const char *text, int length);
Key console_read_key(void);          /* tuş basılana kadar bekler */
int console_key_waiting(void);       /* sırada tuş varsa ekranı çizmek ertelenir */

int clipboard_set(const char *text, int length);
char *clipboard_get(int *length);    /* satır sonları '\n' olur; free ile bırakılır */

#endif
