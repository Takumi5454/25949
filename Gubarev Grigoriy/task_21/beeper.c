#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

volatile sig_atomic_t count = 0;
volatile sig_atomic_t max_beeps = 0;
volatile sig_atomic_t stop = 0;

void on_int(int sig)
{
    (void)sig;
    write(STDOUT_FILENO, "\a", 1);
    count++;
    if (max_beeps > 0 && count >= max_beeps)
        stop = 1;
}

void on_quit(int sig)
{
    (void)sig;
    stop = 1;
}

int main(int argc, char **argv)
{
    int opt;
    while ((opt = getopt(argc, argv, "n:")) != -1) {
        if (opt == 'n') {
            int val = atoi(optarg);
            if (val <= 0) {
                fprintf(stderr, "Invalid count: %s\n", optarg);
                return 1;
            }
            max_beeps = val;
        } else {
            fprintf(stderr, "Usage: %s [-n count]\n", argv[0]);
            return 1;
        }
    }

    struct sigaction sa = {0};

    sa.sa_handler = on_int;
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = on_quit;
    sigaction(SIGQUIT, &sa, NULL);

    printf("Press Ctrl+C to beep, Ctrl+\\ to quit.\n");
    while (!stop)
        pause();

    printf("\nTotal beeps: %d\n", (int)count);
    return 0;
}
