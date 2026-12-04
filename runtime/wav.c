/* WAV recording of the audio streams (--wav). */
#include <SDL3/SDL.h>
#include <string.h>

#include "wav.h"

struct Wav {
    SDL_IOStream *io;
    uint32_t bytes;
    int rate, channels, bits;
};

static void header(Wav *w)
{
    uint8_t h[44];
    uint32_t v;
    uint16_t s;
    memcpy(h, "RIFF", 4);
    v = 36 + w->bytes; memcpy(h + 4, &v, 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    v = 16; memcpy(h + 16, &v, 4);
    s = 1; memcpy(h + 20, &s, 2);
    s = (uint16_t)w->channels; memcpy(h + 22, &s, 2);
    v = (uint32_t)w->rate; memcpy(h + 24, &v, 4);
    v = (uint32_t)(w->rate * w->channels * w->bits / 8); memcpy(h + 28, &v, 4);
    s = (uint16_t)(w->channels * w->bits / 8); memcpy(h + 32, &s, 2);
    s = (uint16_t)w->bits; memcpy(h + 34, &s, 2);
    memcpy(h + 36, "data", 4);
    memcpy(h + 40, &w->bytes, 4);
    SDL_SeekIO(w->io, 0, SDL_IO_SEEK_SET);
    SDL_WriteIO(w->io, h, sizeof h);
    SDL_SeekIO(w->io, 0, SDL_IO_SEEK_END);
}

Wav *wav_open(const char *path, int rate, int channels, int bits)
{
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    if (!io)
        return NULL;
    Wav *w = SDL_calloc(1, sizeof *w);
    *w = (Wav){io, 0, rate, channels, bits};
    header(w);
    return w;
}

void wav_set_format(Wav *w, int rate, int channels, int bits)
{
    if (w && w->bytes == 0) {
        w->rate = rate;
        w->channels = channels;
        w->bits = bits;
        header(w);
    }
}

void wav_write(Wav *w, const void *data, size_t n)
{
    if (!w)
        return;
    SDL_WriteIO(w->io, data, n);
    w->bytes += (uint32_t)n;
}

void wav_close(Wav *w)
{
    if (!w)
        return;
    header(w);
    SDL_CloseIO(w->io);
    SDL_free(w);
}
