/*
 * ЗАДАЧА 12 — Каркас shell (только разбор введённой строки)
 * Цикл REPL: promptline() читает строку -> parseline() разбирает её в массив cmds[]
 * и глобальные переменные infile/outfile/appfile/bkgrnd -> выводим результат разбора.
 * Команды здесь ещё НЕ запускаются (запуск — в задаче 13).
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    int i;
    char line[1024];
    int ncmds;
    char prompt[50];

    (void)argc;
    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof(line)) > 0) {
        if ((ncmds = parseline(line)) <= 0)
            continue;

#ifdef DEBUG
        {
            int k, j;
            for (k = 0; k < ncmds; k++) {
                for (j = 0; cmds[k].cmdargs[j] != (char *)NULL; j++)
                    fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                            k, j, cmds[k].cmdargs[j]);
                fprintf(stderr, "cmds[%d].cmdflag = %o\n", k, cmds[k].cmdflag);
            }
            if (infile != NULL)
                fprintf(stderr, "infile  = %s\n", infile);
            if (outfile != NULL)
                fprintf(stderr, "outfile = %s\n", outfile);
            if (appfile != NULL)
                fprintf(stderr, "appfile = %s\n", appfile);
            fprintf(stderr, "bkgrnd  = %d\n", bkgrnd);
        }
#endif

        for (i = 0; i < ncmds; i++) {
            /* FORK AND EXECUTE — добавляется в задаче 13 */
        }
    }

    return 0;
}
