// user/pingpong.c

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
    int pipe_c2p[2], pipe_p2c[2];
    char buf[1];
    buf[0] = 'p';
    pipe(pipe_c2p);
    pipe(pipe_p2c);
    int childpid = fork();
    if(childpid == 0) {         // child process
        read(pipe_p2c[0], buf, 1);
        printf("%d: received ping\n", getpid());
        write(pipe_c2p[1], buf, 1);
        close(pipe_c2p[0]);
        close(pipe_p2c[1]);
        exit(0);
    }else {                     // parent process
        write(pipe_p2c[1], buf, 1);
        read(pipe_c2p[0], buf, 1);
        printf("%d: received pong\n", getpid());
        wait(0);
        close(pipe_p2c[1]);
        close(pipe_c2p[0]);
    }
    exit(0);
}
