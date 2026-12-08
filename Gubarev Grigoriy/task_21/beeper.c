#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static volatile sig_atomic_t beep_count = 0;
static volatile sig_atomic_t stop = 0;

static void on_sigint(int sig)
{
    (void)sig;
    write(STDOUT_FILENO, "\a", 1);
    beep_count++;
}

static void on_sigquit(int sig)
{
    (void)sig;
    stop = 1;
}

int main(void)
{
    struct sigaction sa_int = {0};
    struct sigaction sa_quit = {0};

    sa_int.sa_handler = on_sigint;
    sa_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa_int, NULL);

    sa_quit.sa_handler = on_sigquit;
    sigaction(SIGQUIT, &sa_quit, NULL);

    printf("Press Ctrl+C to beep, Ctrl+\\ to quit.\n");
    while (!stop)
        pause();

    printf("\nTotal beeps: %d\n", (int)beep_count);
    return 0;
}
