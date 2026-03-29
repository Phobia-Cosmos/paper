// SPDX-License-Identifier: GPL-3.0-only
#define _GNU_SOURCE
#include <sys/stat.h>
#include <sched.h>
#include <stdio.h>
#include <sys/wait.h>
#include <stdlib.h>

#include <getopt.h>
#include <string.h>

#include <fcntl.h>
#include <sys/types.h>
#include <err.h>

#include <unistd.h>

// TODO：请你告诉我整个代码的执行逻辑顺序，以及交互是如何进行的还有为什么要这样设置？
// A: 整体流程是：父进程先 fork 测试程序，再 fork tracer；tracer 先把 ftrace/function_graph 配好，父进程收到“GO”后才放行测试程序执行，最后等待测试结束并收尾关闭 tracing。
// A: 这样设计是为了确保“被测进程一开始运行时，内核 tracing 已经就绪”，否则会漏掉 syscall 最前面的调用图。

void usage()
{
    printf("Usage: ./fg [-o tracer-log] -t tracer_path [-p cpu] [-h] PROG [ARGS]\n");
    exit(0);
}

#ifndef HAVE_PROGRAM_INVOCATION_NAME
extern char *program_invocation_name;
#endif

char buf[256];

void err_and_die(char *m)
{
    fprintf(stderr, "%s: %s\n", program_invocation_name, m);
    kill(0, SIGINT);
    exit(1);
}

int main(int argc, char *argv[])
{
    int c;
    char *log_path = NULL;
    char *tracer_path = NULL;
    //   int fd_log;
    if (argc < 1)
    {
        usage();
    }

    // will use cpu 3 by default.
    int cpu = 3;

    // TODO:为什么ho是连在一起的而t和p之间需要使用:分隔?
    // A: getopt 字符串里没有冒号的选项表示“不带参数”，所以 h 只写 h；o/t/p 后面带冒号表示它们都必须跟一个参数。
    while ((c = getopt(argc, argv, "ho:t:p:")) != -1)
    {
        switch (c)
        {
        case 'h':
            usage();
        case 'o':
        // TODO:这个函数的作用是什么?
        // A: strdup() 把 getopt 返回的 optarg 拷贝一份独立字符串，避免后续继续解析 argv 或修改原缓冲区时出现悬空/别名问题。
            log_path = strdup(optarg);
            break;
        case 't':
            tracer_path = strdup(optarg);
            break;
        case 'p':
            cpu = atoi(optarg);
            break;
        default:
            fprintf(stderr, "Try %s -h\n", program_invocation_name);
            exit(1);
        }
    }

    // TODO:这里是什么?argc和argv的作用有何不同?
    // A: argc 是参数个数，argv 是参数数组；这里 argc -= optind, argv += optind 的作用是“跳过已经被 getopt 消费的选项”，让剩余 argv[0] 正好指向 PROG [ARGS]。
    argc -= optind;
    argv += optind;
    if (argc <= 0)
    {
        err_and_die("must specify PROG [ARGS]");
    }

    if (!log_path)
    {
        err_and_die("must specify -o");
    }

    if (!tracer_path)
    {
        err_and_die("must specify -t");
    }

    //   if ((fd_log = open(log_path, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) {
    //       err(2, "can't open logfile '%s'",log_path);
    //   }

    // start_child
    pid_t pid_test;
    pid_t pid_tracer;

    int pipe_test[2];
    if (pipe(pipe_test) < 0)
    {
        err(1, "pipe test");
    }

    // TODO:这一段代码是在做什么,为什么要提取s?
    // A: process_binary.sh 把“prog arg1 arg2”作为一个字符串传进来，这段代码用 s=strstr(s," ") 的方式原地切开它，得到给 execve() 用的 argv 数组。
    char *test_args[5] = {NULL}; // up to 5 args in cmdline
    char *s = argv[0];
    for (int i = 0; s != NULL && i < 5; ++i)
    {
        test_args[i] = s;
        s = strstr(s, " ");
        if (s)
        {
            *s = '\0';
            ++s;
        }
    }

    fprintf(stderr, "test command: ");
    for (int i = 0; i < 5; ++i)
    {
        if (test_args[i] == NULL)
            break;
        fprintf(stderr, "%s ", test_args[i]);
    }
    fprintf(stderr, "\n");

    if ((pid_test = fork()) == 0)
    {
        char b;
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(cpu, &set);
        sched_setaffinity(getpid(), sizeof(set), &set);

        // TODO:为什么要关闭pipe两侧的交流通道,如果说均关闭,那为什么一开始要打开?
        // A: pipe 一开始是同步屏障；子进程只保留读端并阻塞等待 tracer 就绪，父进程只保留写端，在看到 tracer 输出 GO 之后再写一个字节放行，因此关闭不用的一端是标准做法。
        close(pipe_test[1]);       // close communication to parent
        read(pipe_test[0], &b, 1); // wait for tracer to be ready
        close(pipe_test[0]);       // close communication from parent

        // to either split argv[1] into strings or just run it like this.
        // TODO:这里的执行是父进程还是子进程执行?
        // A: 这里执行 execve() 的是测试程序子进程，不是父进程；父进程还要继续负责同步 tracer、等待测试结束和做清理。
        if (execve(test_args[0], test_args, environ) != 0)
        {
            err(2, "exec %s", test_args[0]);
        }
        // unreachable
        exit(1);
    }

    // TODO:为什么这里还需要再次关闭这个管道?
    // A: 父进程这时只需要向子进程写“开始”信号，不再需要读端，所以再次关闭 pipe_test[0] 是为了避免资源泄漏并明确单向通信方向。
    close(pipe_test[0]);

    int pipe_tracer[2];
    if (pipe(pipe_tracer) < 0)
    {
        err(1, "pipe tracer");
    }

    char pidstr[12] = {0};
    // TODO：sprintf和fprintf的区别是什么？
    // A: sprintf() 是把格式化结果写进内存字符串 pidstr；fprintf() 是把格式化结果写到文件流（这里是 stderr）。
    sprintf(pidstr, "%d", pid_test);
    if ((pid_tracer = fork()) == 0)
    {
        close(pipe_tracer[0]);
        // TODO：帮我解释这个函数的作用是什么？fileno使用的目的是什么？setuid的作用又是？getuid和geteuid？
        // A: dup2(pipe_tracer[1], fileno(stdout)) 把 tracer 子进程的 stdout 重定向到管道，父进程才能读到 GO；fileno(stdout) 只是取 stdout 对应的文件描述符。
        // A: setuid(0) 试图把真实/有效 UID 都切到 root，从而执行需要 root 的 tracing 脚本；getuid() 返回 real UID，geteuid() 返回 effective UID，二者都为 0 才说明提权成功。
        dup2(pipe_tracer[1], fileno(stdout));
        setuid(0);
        if (getuid() != 0 || geteuid() != 0)
        {
            // program needs cap_setuid to run..
            err_and_die("You must be root to trace");
        }

        char cpustr[5];
        sprintf(cpustr, "%d", cpu);

        // run the actual tracer here.. it will give lots of output
        if (execl("/usr/bin/sudo", "sudo", tracer_path, pidstr, log_path, cpustr, NULL) != 0)
        {
            err(2, "tracer failed");
        }
        // unreachable
        exit(1);
    }
    // TODO：这个函数？
    // A: setpgid(pid_tracer, 0) 把 tracer 放进独立进程组，后面 kill(-pid_tracer, SIGTERM) 才能一口气把 sudo + tracer 脚本这一整组都杀掉。
    setpgid(pid_tracer, 0);

    // not going to write to tracer
    close(pipe_tracer[1]);
    fprintf(stderr, "Waiting for tracer to wakeup...");
    fflush(stderr);
    int r = 0;
    while ((r = read(pipe_tracer[0], buf, sizeof(buf))) > 0)
    {
        if (strstr(buf, "GO cpid=") != 0)
        {
            break;
        }
    }

    fprintf(stderr, "OK! now logging..\n");

    write(pipe_test[1], "0", 2);
    close(pipe_test[1]);
    int status = 0;
    waitpid(pid_test, &status, 0);

    // need to wait for log writing to finish reading..
    // need a way to find out that we've exhausted the buffer, this was the
    // ugliest i could come up with..
    // TODO: just forget about cat-ing in the sh script: mmap and read really
    // A: 这句 TODO 的意思是“现在用 shell 脚本 cat trace_pipe 很丑”；当前实现通过轮询 trace 文件是否几乎为空来判断日志是否刷完，后续确实可以改成更直接的 mmap/大块读取。
    // large chunks instead...
    setuid(0);
    int fd_t = open("/sys/kernel/debug/tracing/trace", O_RDONLY);
    while (1)
    {
        lseek(fd_t, 0, SEEK_SET);
        // the file contains only 27 bytes of data when empty
        if (read(fd_t, buf, 32) < 32)
        {
            break;
        }
        usleep(10000);
    }

    kill(-pid_tracer, SIGTERM);
    fprintf(stderr, "---------------Test finished %d-----------------\n", status);
    return 0;
}
