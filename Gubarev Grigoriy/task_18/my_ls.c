#define _POSIX_C_SOURCE 200809L
#include <grp.h>
#include <libgen.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file> [file ...]\n", argv[0]);
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        struct stat st;
        if (lstat(argv[i], &st) == -1) {
            perror(argv[i]);
            continue;
        }

        char perms[11] = {
            S_ISDIR(st.st_mode) ? 'd' : S_ISREG(st.st_mode) ? '-' : '?',
            (st.st_mode & S_IRUSR) ? 'r' : '-',
            (st.st_mode & S_IWUSR) ? 'w' : '-',
            (st.st_mode & S_IXUSR) ? 'x' : '-',
            (st.st_mode & S_IRGRP) ? 'r' : '-',
            (st.st_mode & S_IWGRP) ? 'w' : '-',
            (st.st_mode & S_IXGRP) ? 'x' : '-',
            (st.st_mode & S_IROTH) ? 'r' : '-',
            (st.st_mode & S_IWOTH) ? 'w' : '-',
            (st.st_mode & S_IXOTH) ? 'x' : '-',
            '\0'
        };

        struct passwd *pw = getpwuid(st.st_uid);
        struct group *gr = getgrgid(st.st_gid);

        char size[32] = "";
        if (S_ISREG(st.st_mode))
            snprintf(size, sizeof(size), "%lld", (long long)st.st_size);

        char date[32];
        strftime(date, sizeof(date), "%b %e %H:%M", localtime(&st.st_mtime));

        char path_copy[PATH_MAX];
        strncpy(path_copy, argv[i], sizeof(path_copy) - 1);
        path_copy[sizeof(path_copy) - 1] = '\0';

        printf("%s %3ld %-8s %-8s %10s %s %s\n",
               perms,
               (long)st.st_nlink,
               pw ? pw->pw_name : "?",
               gr ? gr->gr_name : "?",
               size,
               date,
               basename(path_copy));
    }
    return 0;
}
