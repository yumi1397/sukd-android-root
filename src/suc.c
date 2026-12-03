/* su - client for sukd, works from any app uid (no setuid needed)
 * build: gcc -O2 -static -o su suc.c
 * usage: su -c "cmd"   |   su "cmd"   |   su  (interactive single command)
 */
#define _GNU_SOURCE
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKNAME "sukd"

int main(int argc, char **argv) {
    char cmd[8192] = {0};
    if (argc >= 3 && strcmp(argv[1], "-c") == 0) {
        snprintf(cmd, sizeof cmd, "%s", argv[2]);
    } else if (argc >= 2) {
        size_t off = 0;
        for (int i = 1; i < argc; i++) {
            off += snprintf(cmd + off, sizeof cmd - off, "%s%s", i > 1 ? " " : "", argv[i]);
            if (off >= sizeof cmd) break;
        }
    } else {
        if (!fgets(cmd, sizeof cmd, stdin)) return 1;
        size_t l = strlen(cmd);
        if (l && cmd[l - 1] == '\n') cmd[l - 1] = 0;
    }
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    sa.sun_path[0] = '\0';
    strcpy(sa.sun_path + 1, SOCKNAME);
    socklen_t slen = offsetof(struct sockaddr_un, sun_path) + 1 + strlen(SOCKNAME);
    if (connect(fd, (struct sockaddr *)&sa, slen) != 0) {
        fprintf(stderr, "su: cannot connect to sukd (daemon not running?)\n");
        return 2;
    }
    if (write(fd, cmd, strlen(cmd)) < 0) { perror("write"); return 1; }
    char buf[4096];
    ssize_t n;
    int exit_code = 0;
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        if (n > 2 && buf[0] == '_' && buf[1] == '_' && memmem(buf, n, "__DENIED__", 10)) {
            fprintf(stderr, "su: permission denied for this uid\n");
            close(fd);
            return 3;
        }
        char *p = memmem(buf, n, "__EXIT=", 7);
        if (p) {
            exit_code = atoi(p + 7);
            ssize_t keep = p - buf;
            if (keep > 0) write(1, buf, keep);
            break;
        }
        write(1, buf, n);
    }
    close(fd);
    return exit_code;
}