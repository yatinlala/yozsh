/* Unit test the private stream parser with deliberately split control codes. */
#include "../pty.c"
#include <assert.h>

static void feed(const char *s)
{
    while (*s)
        capture((const unsigned char *)s++, 1);
}

static void expect(const char *s, int count, int chars)
{
    char *got = yo_snapshot(0, count, chars);
    assert(!strcmp(got, s));
    free(got);
}

int main(void)
{
    capacity = 40;
    ring = calloc(1, sizeof(*ring) + capacity);
    feed("one\r\n\033[31mtwo\033[0m\r\n\033]0;hidden\007");
    feed("\033[?1049hEDITOR\033[?1049lprogress\rdone\r\n");
    expect("one\ntwo\ndone", 10, 200);
    expect("two\ndone", 2, 200);
    yo_clear();
    expect("", 10, 200);
    feed("0123456789012345678901234567890123456789café");
    expect("56789012345678901234567890123456789café", 10, 200);
    expect("fé", 1, 2);
    free(ring);
}
