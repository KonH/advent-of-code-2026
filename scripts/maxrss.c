/* maxrss: run a command and print its peak resident set size.
 *   maxrss <command> [args...]      -> stderr: "maxrss_kb=<N>"; exit status = the command's
 * Needed because ru_maxrss of a child includes the high-water mark of the process that fork/exec'd it
 * (the kernel folds the pre-exec memory map into the counter), so a tiny static launcher gives an honest number. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: maxrss cmd [args...]\n"); return 2; }
    pid_t pid = fork();
    if (pid == 0) { execv(argv[1], argv + 1); perror("execv"); _exit(127); }
    int status; struct rusage ru;
    if (wait4(pid, &status, 0, &ru) < 0) { perror("wait4"); return 2; }
    fprintf(stderr, "maxrss_kb=%ld\n", ru.ru_maxrss);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
