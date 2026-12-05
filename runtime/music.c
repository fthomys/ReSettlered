/* General MIDI synthesis for the native Miles music driver (sound.c),
 * using TinySoundFont and a SoundFont the player provides. With the music
 * of Die Siedler DS the MIDI only tells dsmusic.c that music is on. */
#include <SDL3/SDL.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define TSF_IMPLEMENTATION
#define TSF_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#ifdef __clang__
/* tsf's offsetof stand-in subtracts from a null pointer */
#pragma GCC diagnostic ignored "-Wnull-pointer-subtraction"
#endif
#include "../third_party/tsf/tsf.h"
#pragma GCC diagnostic pop

#include "host.h"
#include "rt.h"
#include "wav.h"

#define MUSIC_RATE 44100

const char *opt_soundfont;

static tsf *synth;
static SDL_AudioStream *stream;
static Wav *wav;
static bool tried;

static bool find_sf2_in(const char *dir, char *out, size_t outsz)
{
    DIR *d = opendir(dir);
    if (!d)
        return false;
    struct dirent *e;
    bool found = false;
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n > 4 && !strcasecmp(e->d_name + n - 4, ".sf2")) {
            snprintf(out, outsz, "%s/%s", dir, e->d_name);
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

static bool find_soundfont(char *out, size_t outsz)
{
    if (opt_soundfont) {
        snprintf(out, outsz, "%s", opt_soundfont);
        return true;
    }
    const char *env = getenv("S2R_SOUNDFONT");
    if (env && *env) {
        snprintf(out, outsz, "%s", env);
        return true;
    }
    char dir[1024];
    if (find_sf2_in(game_dir, out, outsz))
        return true;
    /* next to the program: where a release would carry one, and where
     * "make soundfont" puts it on Windows */
    const char *base = SDL_GetBasePath();
    if (base) {
        snprintf(dir, sizeof dir, "%ssoundfonts", base);
        if (find_sf2_in(dir, out, outsz))
            return true;
    }
    const char *xdg = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    if (xdg && *xdg) {
        snprintf(dir, sizeof dir, "%s/soundfonts", xdg);
        if (find_sf2_in(dir, out, outsz))
            return true;
    } else if (home) {
        snprintf(dir, sizeof dir, "%s/.local/share/soundfonts", home);
        if (find_sf2_in(dir, out, outsz))
            return true;
    }
    return find_sf2_in("/usr/share/soundfonts", out, outsz) ||
           find_sf2_in("/usr/share/sounds/sf2", out, outsz);
}

/* SDL audio thread, stream locked */
static void SDLCALL render(void *user, SDL_AudioStream *s, int need, int total)
{
    (void)user;
    (void)total;
    float buf[1024 * 2];
    while (need > 0) {
        int frames = need / 8;
        if (frames > 1024)
            frames = 1024;
        if (frames == 0)
            frames = 1;
        tsf_render_float(synth, buf, frames, 0);
        SDL_PutAudioStreamData(s, buf, frames * 8);
        if (wav) {
            int16_t pcm[1024 * 2];
            for (int i = 0; i < frames * 2; i++) {
                float x = buf[i] * 32767.0f;
                pcm[i] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
            }
            wav_write(wav, pcm, (size_t)frames * 4);
        }
        need -= frames * 8;
    }
}

/* A phone has no SoundFont; the DS pieces need none. */
static bool ds_instead(const char *why)
{
    if (!dsmusic_imported())
        return false;
    INFO("%s, playing the music of Die Siedler DS instead", why);
    opt_music = MUSIC_DS;
    dsmusic_open();
    return true;
}

static void music_open(void)
{
    tried = true;
    if (opt_music == MUSIC_OFF)
        return;
    if (opt_music == MUSIC_DS) {
        dsmusic_open();
        return;
    }
    char path[1024];
    if (!find_soundfont(path, sizeof path)) {
        if (ds_instead("no SoundFont found"))
            return;
        WARN("no SoundFont found, music is off; use --soundfont FILE.sf2 "
             "or put one into ~/.local/share/soundfonts");
        return;
    }
    synth = tsf_load_filename(path);
    if (!synth) {
        if (ds_instead("cannot load the SoundFont"))
            return;
        WARN("cannot load SoundFont %s, music is off", path);
        return;
    }
    tsf_set_output(synth, TSF_STEREO_INTERLEAVED, MUSIC_RATE, -6.0f);
    tsf_set_max_voices(synth, 128);
    tsf_channel_set_bank_preset(synth, 9, 128, 0);
    SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, MUSIC_RATE};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, render, NULL);
    if (!stream) {
        WARN("cannot open audio for music: %s", SDL_GetError());
        tsf_close(synth);
        synth = NULL;
        return;
    }
    if (opt_wav) {
        char wpath[1024];
        snprintf(wpath, sizeof wpath, "%s.music.wav", opt_wav);
        wav = wav_open(wpath, MUSIC_RATE, 2, 16);
    }
    SDL_ResumeAudioStreamDevice(stream);
    INFO("music: SoundFont %s", path);
}

bool music_available(void)
{
    if (!tried)
        music_open();
    return synth != NULL || opt_music == MUSIC_DS;
}

void music_reset(void)
{
    if (!music_available() || !synth)
        return;
    SDL_LockAudioStream(stream);
    tsf_reset(synth);
    tsf_channel_set_bank_preset(synth, 9, 128, 0);
    SDL_UnlockAudioStream(stream);
}

void music_shutdown(void)
{
    dsmusic_close();
    if (!stream)
        return;
    SDL_LockAudioStream(stream);
    wav_close(wav);
    wav = NULL;
    SDL_UnlockAudioStream(stream);
}

/* The game's music volume, for the DS pieces. AIL scales every channel's
 * volume (controller 7) by it: a song's channel at 127 arrives as the
 * volume itself, and every one of the 14 songs has such a channel. The
 * slider and the start of a song send all channels at once, while a song
 * fading one of its own channels sends one; so only a burst over several
 * channels counts, and its loudest value is the volume. */
#define BURST_US 2000
#define BURST_CHANNELS 3

static void ds_volume(int ch, int value)
{
    static uint64_t last;
    static uint16_t seen;
    static int count, loudest;
    uint64_t now = host_time_us();
    if (now - last > BURST_US || (seen & 1u << ch)) {
        seen = 0;
        count = loudest = 0;
    }
    last = now;
    seen |= (uint16_t)(1u << ch);
    count++;
    if (value > loudest)
        loudest = value;
    if (count >= BURST_CHANNELS)
        dsmusic_volume(loudest);
}

void music_message(const uint8_t *msg, int len)
{
    if (opt_music == MUSIC_DS) {
        if (len == 3 && (msg[0] & 0xF0) == 0x90 && msg[2])
            dsmusic_note();
        if (len == 3 && (msg[0] & 0xF0) == 0xB0 && msg[1] == 7)
            ds_volume(msg[0] & 0x0F, msg[2]);
        return;
    }
    if (!synth || len < 2)
        return;
    int ch = msg[0] & 0x0F;
    int d1 = msg[1] & 0x7F, d2 = len > 2 ? msg[2] & 0x7F : 0;
    SDL_LockAudioStream(stream);
    switch (msg[0] & 0xF0) {
    case 0x80:
        tsf_channel_note_off(synth, ch, d1);
        break;
    case 0x90:
        if (d2)
            tsf_channel_note_on(synth, ch, d1, d2 / 127.0f);
        else
            tsf_channel_note_off(synth, ch, d1);
        break;
    case 0xB0:
        tsf_channel_midi_control(synth, ch, d1, d2);
        break;
    case 0xC0:
        tsf_channel_set_presetnumber(synth, ch, d1, ch == 9);
        break;
    case 0xE0:
        tsf_channel_set_pitchwheel(synth, ch, d1 | (d2 << 7));
        break;
    default:
        break;      /* aftertouch, SysEx: not used by the synth */
    }
    SDL_UnlockAudioStream(stream);
}
