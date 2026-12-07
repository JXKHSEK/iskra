/* Generates examples/music.wav — a tiny chiptune loop for the game demos.
 * Build & run:
 *   gcc -O2 tools/make_music.c -o tools/make_music.exe -lm
 *   tools/make_music.exe
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define RATE 22050
#define SECONDS 8
#define SAMPLES (RATE * SECONDS)

static uint32_t rng = 0x12345678u;
static double noise(void) {
    rng = rng * 1664525u + 1013904223u;
    return ((rng >> 8) & 0xFFFF) / 32768.0 - 1.0;
}

int main(void) {
    const double notes[] = {
        261.63, 329.63, 392.00, 523.25,
        440.00, 349.23, 392.00, 523.25,
        261.63, 329.63, 392.00, 659.25,
        587.33, 523.25, 392.00, 329.63
    };
    const int step = RATE / 4; /* 16th-ish at 120 bpm */
    int16_t* data = (int16_t*)calloc(SAMPLES, sizeof(int16_t));
    if (!data) return 1;

    for (int i = 0; i < SAMPLES; i++) {
        int index = (i / step) % 16;
        int local = i % step;
        double phase = (double)local / RATE;
        double freq = notes[index];

        /* Square lead with a soft decay. */
        double square = sin(2.0 * M_PI * freq * phase) >= 0.0 ? 1.0 : -1.0;
        double lead = square * 0.18 * exp(-3.0 * phase);

        /* Bass one octave below on every other step. */
        double bass_phase = (double)(i % (step * 2)) / RATE;
        double bass = sin(2.0 * M_PI * freq * 0.5 * bass_phase) * 0.16 *
                      exp(-4.0 * bass_phase);

        /* Light hat. */
        double hat = noise() * 0.035 * exp(-60.0 * phase);

        double mix = lead + bass + hat;
        if (mix > 1.0) mix = 1.0;
        if (mix < -1.0) mix = -1.0;
        data[i] = (int16_t)(mix * 32000);
    }

    FILE* f = fopen("examples/music.wav", "wb");
    if (!f) { free(data); return 1; }

    uint32_t data_size = SAMPLES * 2;
    uint32_t riff_size = 36 + data_size;
    uint16_t channels = 1, bits = 16, block = 2;
    uint32_t rate = RATE, byte_rate = RATE * 2;

    fwrite("RIFF", 1, 4, f);
    fwrite(&riff_size, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    uint32_t fmt_size = 16;
    uint16_t format = 1;
    fwrite(&fmt_size, 4, 1, f);
    fwrite(&format, 2, 1, f);
    fwrite(&channels, 2, 1, f);
    fwrite(&rate, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f);
    fwrite(&block, 2, 1, f);
    fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&data_size, 4, 1, f);
    fwrite(data, 2, SAMPLES, f);
    fclose(f);
    free(data);
    printf("wrote examples/music.wav (%d bytes)\n", (int)(44 + data_size));
    return 0;
}
