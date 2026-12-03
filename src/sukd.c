/* sukd - root daemon over abstract unix socket, peer-cred authorized
 * build: gcc -O2 -static -o sukd sukd.c
 * run as root: /data/local/tmp/sukd &
 */
#define _GNU_SOURCE
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>

#define SOCKNAME "sukd"
#define ALLOWFILE "/data/local/tmp/sukd.allow"
#define MAXCMD 8192

static int uid_allowed(uid_t uid) {
    if (uid == 0) return 1;
    FILE *f = fopen(ALLOWFILE, "r");
    if (!f) return 0;
    char line[256];
    int ok = 0;
    while (fgets(line, sizeof line, f)) {
        unsigned long v = strtoul(line, NULL, 10);
        if ((uid_t)v == uid) { ok = 1; break; }
    }
    fclose(f);
    return ok;
}

static void run_cmd(int fd, const char *cmd) {
    int p[2];
    if (pipe(p) != 0) { return; }
    pid_t pid = fork();
    if (pid == 0) {
        dup2(p[1], 1);
        dup2(p[1], 2);
        close(p[0]); close(p[1]);
        setsid();
        execl("/system/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    close(p[1]);
    char buf[4096];
    ssize_t n;
    while ((n = read(p[0], buf, sizeof buf)) > 0) {
        if (write(fd, buf, n) != n) break;
    }
    close(p[0]);
    int st = 0;
    if (pid > 0) waitpid(pid, &st, 0);
    char tail[64];
    int len = snprintf(tail, sizeof tail, "\n__EXIT=%d__\n", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
    write(fd, tail, len);
}

int main(void) {
    signal(SIGCHLD, SIG_IGN);
    chmod("/data/local/tmp/sukd.allow", 0644);
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s < 0) { perror("socket"); return 1; }
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    sa.sun_path[0] = '\0';
    strcpy(sa.sun_path + 1, SOCKNAME);
    socklen_t slen = offsetof(struct sockaddr_un, sun_path) + 1 + strlen(SOCKNAME);
    if (bind(s, (struct sockaddr *)&sa, slen) != 0) { perror("bind"); return 1; }
    if (listen(s, 16) != 0) { perror("listen"); return 1; }
    for (;;) {
        int c = accept(s, NULL, NULL);
        if (c < 0) { if (errno == EINTR) continue; break; }
        struct ucred cr;
        socklen_t cl = sizeof cr;
        if (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &cr, &cl) != 0) { close(c); continue; }
        char cmd[MAXCMD];
        ssize_t n = read(c, cmd, sizeof cmd - 1);
        if (n <= 0) { close(c); continue; }
        cmd[n] = '\0';
        if (!uid_allowed(cr.uid)) {
            const char *msg = "__DENIED__\n";
            write(c, msg, strlen(msg));
            close(c);
            continue;
        }
        run_cmd(c, cmd);
        close(c);
    }
    return 0;
}