#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/param.h"
#include "user/user.h"

int main(int argc, char *argv[]) {
    char *new_argv[MAXARG];
    char buf[512];
    int i;

    if (argc < 2) {
        fprintf(2, "Usage: xargs <command> [args...]\n");
        exit(1);
    }

    // 复制 xargs 后的初始命令和参数
    for (i = 1; i < argc; i++) {
        new_argv[i - 1] = argv[i];
    }

    int n;
    int k = 0;
    char c;
    // 2. 循环读取标准输入 [1]
    while ((n = read(0, &c, 1)) > 0) {
        if (c == '\n') {
            buf[k] = '\0';
            
            new_argv[argc - 1] = buf; // 将读入的行作为追加参数 
            new_argv[argc] = 0;       // 空指针结尾 

            // 为每一行 fork 一个子进程 
            if (fork() == 0) {
                exec(new_argv[0], new_argv);
                fprintf(2, "xargs: exec failed\n");
                exit(1);
            }
            wait(0); // 等待命令执行完毕 
            k = 0;
        } else {
            if (k < sizeof(buf) - 1) {
                buf[k++] = c;
            }
        }
    }
    exit(0);
}