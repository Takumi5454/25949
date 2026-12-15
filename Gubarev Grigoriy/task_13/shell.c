/*
 * ЗАДАЧА 13 — Исполнение команд в shell (fork + execvp + waitpid)
 * Для каждой команды из cmds[] создаём дочерний процесс, запускаем её через execvp(),
 * ждём завершения через waitpid() и выводим сообщение при ненулевом коде или сигнале.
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

        /* FORK AND EXECUTE */
        for (i = 0; i < ncmds; i++) {
            pid_t pid = fork();
            if (pid < 0) {
                perror("fork");
                continue;
            }
            if (pid == 0) {
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            } else {
                int status;
                if (waitpid(pid, &status, 0) == -1) {
                    perror("waitpid");
                } else if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                    fprintf(stderr, "Command exited with status %d\n", WEXITSTATUS(status));
                } else if (WIFSIGNALED(status)) {
                    fprintf(stderr, "Command terminated by signal %d\n", WTERMSIG(status));
                }
            }
        }
    }

    return 0;
}
