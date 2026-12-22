/* Only the relay writes the shared ring. Never record input: echo and
 * password handling belong to the slave's line discipline. */
#define _GNU_SOURCE
#include "yo.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static struct {
    _Atomic uint64_t seq, end, requested, synced;
    unsigned char data[];
} *ring;
static size_t capacity;
static int relayed;
/* Private barrier: prefix, 16 hex digits, BEL. ESC occurs only at the start. */
#define SYNC_PREFIX "\033_yozsh-sync;"
enum { SYNC_DIGITS = sizeof(SYNC_PREFIX) - 1, SYNC_LEN = SYNC_DIGITS + 17 };
static unsigned char held[SYNC_LEN];
static size_t nheld;
static uint64_t cleared;
static volatile sig_atomic_t resized, stopping;

static void notify(int sig)
{
    if (sig == SIGWINCH)
        resized = 1;
    else
        stopping = sig;
}

/* Keep the escape parser across read boundaries. Skip OSC/DCS strings,
 * cursor/colour sequences and alternate-screen redraws. The terminal
 * itself always receives the original bytes. */
static void capture(const unsigned char *buf, size_t len)
{
    static enum { NORMAL, ESC, CSI, STRING, STRING_ESC, CHARSET } state;
    static char arg[32];
    static size_t n;
    static int alt;
    uint64_t end = ring->end;
    atomic_fetch_add(&ring->seq, 1);
    for (size_t i = 0; i < len; i++) {
        unsigned char c = buf[i];
        switch (state) {
        case NORMAL:
            if (c == 27)
                state = ESC;
            else if (!alt &&
                     ((c >= 32 && c != 127) || c == '\n' || c == '\r' || c == '\t' || c == '\b'))
                ring->data[end++ % capacity] = c;
            break;
        case ESC:
            if (c == '[') {
                n = 0;
                state = CSI;
            } else if (c && strchr("]PX^_", c))
                state = STRING;
            else
                state = c >= 32 && c <= 47 ? CHARSET : NORMAL;
            break;
        case CSI:
            if (c >= 64 && c <= 126) {
                arg[n] = 0;
                if ((c == 'h' || c == 'l') &&
                    (!strcmp(arg, "?1049") || !strcmp(arg, "?1047") || !strcmp(arg, "?47")))
                    alt = c == 'h';
                state = NORMAL;
            } else if (n < sizeof(arg) - 1)
                arg[n++] = c;
            break;
        case STRING:
            if (c == 7)
                state = NORMAL;
            else if (c == 27)
                state = STRING_ESC;
            break;
        case STRING_ESC:
            state = c == '\\' ? NORMAL : STRING;
            break;
        case CHARSET:
            state = NORMAL;
            break;
        }
    }
    ring->end = end;
    atomic_fetch_add(&ring->seq, 1);
}

/* Remove barriers, even when split between reads. Anything else passes
 * through unchanged; out needs room for len + SYNC_LEN bytes. */
static size_t strip_sync(const unsigned char *in, size_t len, unsigned char *out, uint64_t *sync)
{
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = in[i];
        for (;;) {
            int match = nheld < SYNC_DIGITS    ? c == (unsigned char)SYNC_PREFIX[nheld]
                        : nheld < SYNC_LEN - 1 ? c && strchr("0123456789abcdef", c) != NULL
                                               : c == 7;
            if (match) {
                held[nheld++] = c;
                if (nheld == SYNC_LEN) {
                    held[SYNC_LEN - 1] = 0;
                    *sync = strtoull((char *)held + SYNC_DIGITS, NULL, 16);
                    nheld = 0;
                }
                break;
            }
            if (!nheld) {
                out[n++] = c;
                break;
            }
            memcpy(out + n, held, nheld);
            n += nheld;
            nheld = 0;
        }
    }
    return n;
}

/* A command can finish before the relay has read its output. Send a barrier
 * down the same ordered stream and wait, briefly, for the relay to read it. */
static void synchronize(void)
{
    if (!relayed)
        return;
    int fd = open("/dev/tty", O_WRONLY | O_NOCTTY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return;
    struct pollfd ready = {fd, POLLOUT, 0};
    /* A background job must not stop itself under stty tostop. */
    if (tcgetpgrp(fd) == getpgrp() && poll(&ready, 1, 250) == 1 && (ready.revents & POLLOUT)) {
        char marker[SYNC_LEN + 1];
        uint64_t id = atomic_fetch_add(&ring->requested, 1) + 1;
        snprintf(marker, sizeof marker, SYNC_PREFIX "%016llx\a", (unsigned long long)id);
        if (write(fd, marker, SYNC_LEN) == SYNC_LEN) {
            struct timespec pause = {0, 100000}, now, start;
            clock_gettime(CLOCK_MONOTONIC, &start);
            while (ring->synced < id) {
                nanosleep(&pause, NULL);
                clock_gettime(CLOCK_MONOTONIC, &now);
                if ((now.tv_sec - start.tv_sec) * 1000 + (now.tv_nsec - start.tv_nsec) / 1000000 >=
                    250)
                    break;
            }
        }
    }
    close(fd);
}

int yo_capturing(void) { return ring != NULL; }
uint64_t yo_mark(void)
{
    synchronize();
    return ring ? ring->end : 0;
}
void yo_clear(void) { cleared = yo_mark(); }

char *yo_snapshot(uint64_t start, int lines, int chars)
{
    if (!ring || lines <= 0 || chars <= 0)
        return strdup("");
    synchronize();
    char *raw = malloc(capacity + 1);
    if (!raw)
        return NULL;
    size_t len = 0;
    if (start < cleared)
        start = cleared;
    for (int attempt = 0; attempt < 20; attempt++) {
        uint64_t seq = ring->seq, end = ring->end;
        if (seq & 1)
            continue;
        len = end > start ? end - start : 0;
        if (len > capacity)
            len = capacity;
        size_t pos = (end - len) % capacity;
        size_t first = capacity - pos < len ? capacity - pos : len;
        memcpy(raw, ring->data + pos, first);
        memcpy(raw + first, ring->data, len - first);
        atomic_thread_fence(memory_order_seq_cst);
        if (seq == ring->seq)
            break;
        len = 0;
    }
    size_t out = 0, row = 0;
    for (size_t i = 0; i < len; i++) {
        char c = raw[i];
        if (c == '\r') {
            if (i + 1 < len && raw[i + 1] != '\n' && raw[i + 1] != '\r')
                out = row;
        } else if (c == '\b') {
            if (out > row) {
                do {
                    out--;
                } while (out > row && (raw[out] & 0xc0) == 0x80);
            }
        } else {
            raw[out++] = c;
            if (c == '\n')
                row = out;
        }
    }
    while (out && raw[out - 1] == '\n')
        out--;
    size_t i = out;
    while (i && chars > 0) {
        if (raw[i - 1] == '\n' && !--lines)
            break;
        if ((raw[--i] & 0xc0) != 0x80)
            chars--;
    }
    while (i < out && (raw[i] & 0xc0) == 0x80)
        i++;
    memmove(raw, raw + i, out - i);
    raw[out - i] = 0;
    return raw;
}

static int send_all(int fd, const unsigned char *buf, size_t n)
{
    while (n && !stopping) {
        ssize_t k = write(fd, buf, n);
        if (k < 0 && errno == EINTR)
            continue;
        if (k <= 0)
            return -1;
        buf += k;
        n -= k;
    }
    return 0;
}

static int watch(pid_t child)
{
#ifdef SYS_pidfd_open
    return syscall(SYS_pidfd_open, child, 0);
#else
    (void)child;
    return -1;
#endif
}

static void relay(int master, pid_t child, const struct termios *saved)
{
    struct sigaction sa = {.sa_handler = notify};
    sigemptyset(&sa.sa_mask);
    sigaction(SIGWINCH, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);
    signal(SIGCHLD, SIG_DFL);
    /* A large paste can fill the slave input queue while the foreground
     * process fills its output queue. Never block the pump on input. */
    int flags = fcntl(master, F_GETFL);
    if (flags >= 0)
        fcntl(master, F_SETFL, flags | O_NONBLOCK);
    struct termios raw = *saved;
    cfmakeraw(&raw);
    tcsetattr(0, TCSANOW, &raw);
    unsigned char input[1024], output[16384], visible[sizeof output + SYNC_LEN];
    size_t pending = 0, offset = 0;
    int status = 0, exited = 0;
    /* The kernel makes this readable when zsh exits, so the relay can sleep
     * until something happens. Without it, check every 250 ms. */
    int shell = watch(child);
    struct timespec now = {0, 0}, tick = {0, 250000000};
    /* Hold these signals until ppoll, so one that arrives just before it
     * still wakes it. Elsewhere they are not held, so they can still
     * interrupt a write to the terminal that is stuck. */
    sigset_t wake, normal;
    sigemptyset(&wake);
    sigaddset(&wake, SIGWINCH);
    sigaddset(&wake, SIGHUP);
    sigaddset(&wake, SIGTERM);
    resized = 1;
    for (;;) {
        sigprocmask(SIG_BLOCK, &wake, &normal);
        if (stopping) {
            sigprocmask(SIG_SETMASK, &normal, NULL);
            break;
        }
        if (resized) {
            struct winsize size;
            resized = 0;
            if (!ioctl(0, TIOCGWINSZ, &size))
                ioctl(master, TIOCSWINSZ, &size);
        }
        if (!exited && shell < 0)
            exited = waitpid(child, &status, WNOHANG) == child;
        struct pollfd fds[] = {{0, pending ? 0 : POLLIN, 0},
                               {master, POLLIN | (pending ? POLLOUT : 0), 0},
                               {exited ? -1 : shell, POLLIN, 0}};
        int rc = ppoll(fds, 3, exited ? &now : shell < 0 ? &tick : NULL, &normal);
        int err = errno;
        sigprocmask(SIG_SETMASK, &normal, NULL);
        if (rc < 0 && err == EINTR)
            continue;
        if (rc < 0 || (exited && !(fds[1].revents & POLLIN)))
            break;
        /* Output zsh wrote just before it exited may not have shown up in
         * this round. The next round drains it without waiting. */
        if (fds[2].revents & POLLIN) {
            exited = waitpid(child, &status, WNOHANG) == child;
            if (!exited) {
                close(shell);
                shell = -1;
            }
            continue;
        }
        if (fds[1].revents & (POLLIN | POLLHUP | POLLERR)) {
            ssize_t n = read(master, output, sizeof output);
            if (n < 0 && (errno == EINTR || errno == EAGAIN))
                continue;
            if (n <= 0)
                break;
            uint64_t sync = 0;
            size_t len = strip_sync(output, n, visible, &sync);
            capture(visible, len);
            /* Ignore forged or stale identifiers. */
            if (sync > ring->synced && sync <= ring->requested)
                ring->synced = sync;
            if (send_all(1, visible, len))
                break;
        }
        if (fds[0].revents & (POLLHUP | POLLERR))
            break;
        if (fds[0].revents & POLLIN) {
            ssize_t n = read(0, input, sizeof input);
            if (n < 0 && (errno == EINTR || errno == EAGAIN))
                continue;
            if (n <= 0)
                break;
            pending = n;
            offset = 0;
        }
        if (fds[1].revents & POLLOUT) {
            ssize_t n = write(master, input + offset, pending);
            if (n < 0 && (errno == EINTR || errno == EAGAIN))
                continue;
            if (n <= 0)
                break;
            offset += n;
            pending -= n;
        }
    }
    if (shell >= 0)
        close(shell);
    send_all(1, held, nheld);
    tcsetattr(0, TCSANOW, saved);
    close(master);
    if (!exited) {
        if (stopping)
            kill(child, stopping);
        while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
        }
    }
    _exit(WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
}

void yo_pty_init(void)
{
    struct termios term;
    struct winsize size;
    struct stat tty, other;
    int master, slave;
    const char *bytes = getenv("YOZSH_SCROLLBACK_BYTES");
    if (tcgetpgrp(0) != getpgrp() || tcgetattr(0, &term) || ioctl(0, TIOCGWINSZ, &size) ||
        fstat(0, &tty))
        return;
    for (int fd = 1; fd <= 2; fd++)
        if (fstat(fd, &other) || tty.st_rdev != other.st_rdev || !isatty(fd))
            return;
    capacity = 1024 * 1024;
    if (bytes) {
        char *end;
        unsigned long value = strtoul(bytes, &end, 10);
        if (!*bytes || *end || value > 256UL * 1024 * 1024) {
            fprintf(stderr, "yo: invalid YOZSH_SCROLLBACK_BYTES; capture disabled\n");
            return;
        }
        capacity = value;
    }
    if (!capacity || openpty(&master, &slave, NULL, &term, &size))
        return;
    size_t len = sizeof(*ring) + capacity;
    ring = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (ring != MAP_FAILED) {
        pid_t child = fork();
        if (child > 0) {
            close(slave);
            relay(master, child, &term);
        } else if (!child) {
            close(master);
            if (setsid() < 0 || ioctl(slave, TIOCSCTTY, 0))
                _exit(1);
            for (int i = 0; i < 3; i++)
                if (dup2(slave, i) < 0)
                    _exit(1);
            close(slave);
            relayed = 1;
            return;
        }
        munmap(ring, len);
    }
    ring = NULL;
    close(master);
    close(slave);
}
