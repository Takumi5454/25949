#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include "shell.h"

int promptline(char *prompt, char *line, int sizline)
{
    int n = 0;

    write(1, prompt, strlen(prompt));
    while (1) {
        ssize_t r = read(0, (line + n), (size_t)(sizline - n - 1));
        if (r <= 0) {
            *(line + n) = '\0';
            return n;
        }
        n += (int)r;
        *(line + n) = '\0';

        /* check to see if command line extends onto next line */
        if (n >= 2 && *(line + n - 2) == '\\' && *(line + n - 1) == '\n') {
            *(line + n) = ' ';
            *(line + n - 1) = ' ';
            *(line + n - 2) = ' ';
            continue;
        }
        return n;
    }
}
