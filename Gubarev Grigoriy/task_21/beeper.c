#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

volatile sig_atomic_t count = 0;
volatile sig_atomic_t stop = 0;

void on_int(int sig)
{
    (void)sig;
    write(STDOUT_FILENO, "\a", 1);
    count++;
}

void on_quit(int sig)
{
    (void)sig;
    stop = 1;
}

int main(void)
{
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
