// user/find.c

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fs.h"
#include "user/user.h"


char* get_fmtname(char *path) {
    char *p;
    // 从后往前查找第一个 '/'
    for(p=path+strlen(path); p >= path && *p != '/'; p--);
    p++;
    return p;
}

void find(char *path, char *name) {
    char buf[512], *p;
    int fd;
    struct dirent de;
    struct stat st;

    if ((fd = open(path, 0)) < 0) {
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }

    if (fstat(fd, &st) < 0) {
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    if (strcmp(get_fmtname(path), name) == 0) {
        fprintf(1, "%s\n", path);
    }
    
    switch (st.type) {
        case T_FILE:
            if (strcmp(get_fmtname(path), name) == 0) {
                fprintf(1, "%s\n", path);
            }
            break;
        case T_DIR:
            if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf) {
                fprintf(2, "find: path too long\n");
                break;
            }
            strcpy(buf, path);
            p = buf + strlen(buf);
            *p++ = '/';

            while (read(fd, &de, sizeof(de)) == sizeof(de)) {
                if(strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0) {
                    continue;    // 根目录和上级目录直接跳过,避免死循环
                }
                if (de.inum == 0) continue;     // 空目录直接跳过

                // 构造子目录路径
                memmove(p, de.name, DIRSIZ);
                p[DIRSIZ] = 0;

                if (stat(buf, &st) < 0) {
                    fprintf(2, "find: cannot stat %s\n", buf);
                    continue;
                }

                find(buf, name);      // 递归查找
            }
            break;
    }
    close(fd);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(2, "Usage: find path name\n");
        exit(1);
    }
    find(argv[1], argv[2]);
    exit(0);
}