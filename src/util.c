#include <stdio.h>

#include "theme.h"

static uint32_t rnd_state = 1;

void rnd_seed(uint32_t seed)
{
    rnd_state = seed ? seed : 1;
    for (int i = 0; i < 16; i++)
        rnd();
}

uint32_t rnd(void)
{
    rnd_state ^= rnd_state << 13;
    rnd_state ^= rnd_state >> 17;
    rnd_state ^= rnd_state << 5;
    return rnd_state;
}

void *renew(void *old, size_t n, size_t size)
{
    free(old);
    void *p = calloc(n ? n : 1, size);
    if (!p) {
        term_close();
        fprintf(stderr, "ndd: out of memory\n");
        exit(1);
    }
    return p;
}
