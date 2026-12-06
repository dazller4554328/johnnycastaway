/*
 * Test host that imitates xfce4-screensaver / xscreensaver:
 * it creates a plain X window, exports its id as XSCREENSAVER_WINDOW,
 * runs the given command inside it for a number of seconds, then quits.
 *
 *   embed_host <width> <height> <seconds> <command> [args...]
 */

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include <X11/Xlib.h>

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr, "usage: %s <width> <height> <seconds> <command> [args...]\n", argv[0]);
        return 2;
    }

    int width   = atoi(argv[1]);
    int height  = atoi(argv[2]);
    int seconds = atoi(argv[3]);

    Display *dpy = XOpenDisplay(NULL);
    if (dpy == NULL) {
        fprintf(stderr, "embed_host: cannot open display\n");
        return 2;
    }

    int screen = DefaultScreen(dpy);
    Window win = XCreateSimpleWindow(dpy, RootWindow(dpy, screen), 0, 0,
                                     width, height, 0,
                                     BlackPixel(dpy, screen), BlackPixel(dpy, screen));
    XStoreName(dpy, win, "embed_host");
    XMapWindow(dpy, win);
    XSync(dpy, False);

    char id[32];
    snprintf(id, sizeof(id), "0x%lX", (unsigned long) win);
    setenv("XSCREENSAVER_WINDOW", id, 1);
    printf("embed_host: window %s (%dx%d)\n", id, width, height);
    fflush(stdout);

    pid_t pid = fork();
    if (pid == 0) {
        execvp(argv[4], &argv[4]);
        perror("embed_host: exec");
        _exit(127);
    }

    int status = 0;
    for (int i = 0; i < seconds * 10; i++) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            fprintf(stderr, "embed_host: child exited early (status %d)\n",
                    WIFEXITED(status) ? WEXITSTATUS(status) : -1);
            XCloseDisplay(dpy);
            return 1;
        }
        usleep(100000);
    }

    kill(pid, SIGTERM);
    waitpid(pid, &status, 0);
    XDestroyWindow(dpy, win);
    XCloseDisplay(dpy);
    printf("embed_host: child ran for %d seconds, ok\n", seconds);
    return 0;
}
