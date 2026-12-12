// Sliding analysis window: a ring buffer holding the last 2048 samples that becomes ready every
// 512 new samples, giving a new analysis every 64 ms.

#include "window.h"

#include <string.h>

void window_reset(window_t *w)
{
    w->head = 0;
    w->filled = 0;
    w->since_copy = 0;
}

void window_push(window_t *w, const float *x, int n)
{
    for (int i = 0; i < n; i++) {
        w->buf[w->head] = x[i];
        w->head = (w->head + 1) % WINDOW_SIZE;
    }
    w->filled += n;
    if (w->filled > WINDOW_SIZE) {
        w->filled = WINDOW_SIZE;
    }
    w->since_copy += n;
}

bool window_ready(const window_t *w)
{
    return w->filled == WINDOW_SIZE && w->since_copy >= WINDOW_HOP;
}

void window_copy(window_t *w, float out[WINDOW_SIZE])
{
    // The oldest sample sits at head (the buffer is full when this is called).
    int older = WINDOW_SIZE - w->head;
    memcpy(out, &w->buf[w->head], older * sizeof(float));
    memcpy(&out[older], w->buf, w->head * sizeof(float));
    w->since_copy = 0;
}
