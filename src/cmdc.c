#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stddef.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <errno.h>

/* usage: cmdc <sock> <command> [type] [lenmode]
   lenmode 0 = offset+1+nlen (default)
   lenmode 1 = offset+2+nlen (includes trailing NUL in name)
   lenmode 2 = offset+1+nlen+1 same as 1                             */
int main(int argc, char **argv)
{
    struct sockaddr_un sa;
    socklen_t alen;
    int fd, n, type = SOCK_STREAM, lm = 0;
    char buf[8192];
    char cmd[2048];
    size_t nlen;

    if (argc < 3) { fprintf(stderr, "usage: cmdc <sock> <cmd> [type] [lenmode]\n"); return 2; }
    if (argc > 3) type = atoi(argv[3]);
    if (argc > 4) lm  = atoi(argv[4]);

    nlen = strlen(argv[1]);
    if (nlen > 100) nlen = 100;

    snprintf(cmd, sizeof(cmd), "%s\n", argv[2]);

    memset(&sa, 0, sizeof(sa));
    sa.sun_family = AF_UNIX;
    sa.sun_path[0] = 0;
    memcpy(sa.sun_path + 1, argv[1], nlen);
    if (lm == 0) alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + nlen);
    else         alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 2 + nlen);

    fd = socket(AF_UNIX, type, 0);
    if (fd < 0) { perror("socket"); return 1; }

    if (connect(fd, (struct sockaddr *)&sa, alen) < 0) {
        fprintf(stderr, "connect(type=%d,len=%d): %s\n", type, (int)alen, strerror(errno));
        return 1;
    }

    if (send(fd, cmd, strlen(cmd), 0) < 0) { perror("send"); return 1; }

    while (1) {
        fd_set rf;
        struct timeval tv;
        FD_ZERO(&rf); FD_SET(fd, &rf);
        tv.tv_sec = 10; tv.tv_usec = 0;
        n = select(fd + 1, &rf, NULL, NULL, &tv);
        if (n <= 0) break;
        n = (int)recv(fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;
        buf[n] = 0;
        fputs(buf, stdout);
    }
    close(fd);
    return 0;
}