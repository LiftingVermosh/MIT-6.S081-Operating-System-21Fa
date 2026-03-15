// user/primes.c

#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

void sieve(int pipe_input) {
    int temp;       //首次读入值

    if(read(pipe_input, &temp, sizeof(int)) == 0) {
        close(pipe_input);
        exit(0);
    }

    printf("prime %d\n", temp);
    int pipe_output[2];
    pipe(pipe_output);

    if(fork() == 0) {   // 子进程
        close(pipe_output[1]);      // subprocess 不写右 pipe
        close(pipe_input);          // 关闭左侧读端避免覆盖当前 process 素数值
        sieve(pipe_output[0]);
    } else {   // 父进程
        close(pipe_output[0]);      // parentprocess 不读右 pipe
        int n;
        while(read(pipe_input, &n, sizeof(int)) > 0) {
            if(n % temp != 0) {     // 若 n 非当前素数倍数，传入子进程
                write(pipe_output[1], &n, sizeof(int));
            }
        }    
        close(pipe_output[1]);      // 关闭右侧写端使 subprocess 返回 0
        close(pipe_input);
        wait(0);
        exit(0);
    }
}

void prime(int n) {
    int pipe_input[2];
    pipe(pipe_input);
    
    if(fork() == 0) {   // 子进程
        close(pipe_input[1]);       // 关闭左侧写端
        sieve(pipe_input[0]);       
    } else {   // 父进程
        close(pipe_input[0]);       // 关闭左侧读端
        for(int i = 2; i <= n; i++) {
            write(pipe_input[1], &i, sizeof(int));
        }
        close(pipe_input[1]);
        wait(0);
    }
    exit(0);
}

int main(int argc, char *argv[]) {
    // int n;
    // if(argc!= 2) {
    //     printf("Usage: prime n\n");
    //     exit(1);
    // }
    // n = atoi(argv[1]);
    prime(35);
    exit(0);
}