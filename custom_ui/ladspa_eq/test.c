/* Checks the equalizer on a PC; run by tools/sound-test.py. */
#include "carpi_eq.c"

#define N 2048
static int failed;

static void set(int bass, int mid, int treble, int loud) {
    carpi_eq_params_t p = { CARPI_EQ_MAGIC, bass, mid, treble, loud };
    FILE *f = fopen(CARPI_EQ_PARAMS_PRIMARY_PATH, "wb");
    if (!f || fwrite(&p, sizeof p, 1, f) != 1) exit(2);
    fclose(f);
}

/* Plays a tone, changes the setting while it plays, returns the change in level in dB. */
static float level(unsigned long rate, float hz, float amp, int b, int m, int t, int l) {
    static float in[2][N], out[2][N];
    double si = 0, so = 0;
    unsigned long n = 0;
    LADSPA_Handle h = instantiate(0, rate);
    for (int c = 0; c < 2; c++) { connect_port(h, c, in[c]); connect_port(h, c + 2, out[c]); }
    set(0, 0, 0, 0);
    activate(h);
    for (int k = 0; k < 60; k++) {
        if (k == 10) set(b, m, t, l);
        for (int i = 0; i < N; i++, n++) in[0][i] = in[1][i] = amp * sin(2 * M_PI * hz * n / rate);
        run(h, N);
        for (int i = 0; i < N; i++) {
            if (!isfinite(out[0][i]) || fabsf(out[0][i]) > 1.0001f || out[0][i] != out[1][i]) {
                printf("FAIL  equalizer %d/%d/%d loudness %d: bad sound at %lu Hz\n", b, m, t, l, rate);
                failed++; cleanup(h); return 0;
            }
            if (k >= 30) { si += in[0][i] * in[0][i]; so += out[0][i] * out[0][i]; }
        }
    }
    cleanup(h);
    return 10 * log10(so / si);
}

static void expect(const char *what, float got, float want, float tolerance) {
    if (fabsf(got - want) <= tolerance) return;
    printf("FAIL  %s: %+.1f dB instead of %+.1f\n", what, got, want);
    failed++;
}

int main(void) {
    unsigned long rates[] = { 48000, 44100, 16000 };
    for (int r = 0; r < 3; r++) {
        unsigned long fs = rates[r];
        for (int g = -6; g <= 6; g++) {
            expect("bass, at 25 Hz", level(fs, 25, 0.1, g, 0, 0, 0), g, 0.4);
            expect("bass, at 3 kHz", level(fs, 3000, 0.1, g, 0, 0, 0), 0, 0.2);
            expect("middle, at 1 kHz", level(fs, 1000, 0.1, 0, g, 0, 0), g, 0.2);
            expect("treble, at 200 Hz", level(fs, 200, 0.1, 0, 0, g, 0), 0, 0.2);
            if (fs > 40000) expect("treble, at 18 kHz", level(fs, 18000, 0.1, 0, 0, g, 0), g, 0.6);
        }
        expect("loudness, at 20 Hz", level(fs, 20, 0.1, 0, 0, 0, 1), 3, 0.3);
        expect("loudness, at 1 kHz", level(fs, 1000, 0.1, 0, 0, 0, 1), 0, 0.2);
        if (fs > 40000) expect("loudness, at 19 kHz", level(fs, 19000, 0.1, 0, 0, 0, 1), 2.5, 0.4);
        /* Everything up, music at full level: must stay within range */
        level(fs, 60, 1.0, 6, 6, 6, 1);
        level(fs, 1000, 1.0, 6, 6, 6, 1);
    }
    if (!failed) printf("ok    equalizer: every slider position and loudness, at 48, 44.1 and 16 kHz\n");
    return failed > 0;
}
