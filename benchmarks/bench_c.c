/*
 * bench_c.c - the baseline: upstream's C API called directly, with the same work `bloodtts bench` does.
 *
 *   bench_c <models-folder> <data-dir> <voice.mtv> <voice transcript> <lang> <text> <runs> <threads> [seed]
 *
 * One model, opened once; `runs` passes over `text` as one call each; one JSON line per pass and a summary line,
 * in the same fields as `bloodtts bench`. Keep the text under 220 bytes so that bloodtts speaks it in one piece too.
 * BloodTTS's own file (MIT); uses neutts.h unmodified.
 */
#define _POSIX_C_SOURCE 200809L
#include "neutts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

typedef struct { struct timespec t0; double first_ms; size_t samples; } pass;

static double ms_since(const struct timespec * t0) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double) (t.tv_sec - t0->tv_sec) * 1e3 + (double) (t.tv_nsec - t0->tv_nsec) / 1e6;
}

static int on_audio(const float * samples, size_t n, void * user) {
    pass * p = (pass *) user;
    (void) samples;
    if (p->first_ms < 0) p->first_ms = ms_since(&p->t0);
    p->samples += n;
    return 1;
}

int main(int argc, char ** argv) {
    if (argc < 9) {
        fprintf(stderr, "usage: bench_c <models> <data-dir> <voice.mtv> <transcript> <lang> <text> <runs> <threads> [seed]\n");
        return 2;
    }
    char backbone[2048], decoder[2048];
    snprintf(backbone, sizeof backbone, "%s/neutts-backbone-q8_0.gguf", argv[1]);
    snprintf(decoder, sizeof decoder, "%s/neutts-decoder-q8_0.gguf", argv[1]);
    const char * lang = argv[5], * text = argv[6];
    const int runs = atoi(argv[7]);
    const uint64_t seed = argc > 9 ? strtoull(argv[9], NULL, 10) : 1;

    neutts_options o = neutts_options_default();
    o.data_dir = argv[2];
    o.n_threads = atoi(argv[8]);
    o.telemetry = 0;
    o.neural_engine = NEUTTS_NEURAL_ENGINE_OFF;
    neutts_model * model = NULL;
    neutts_voice * voice = NULL;
    struct timespec t0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (neutts_model_open(backbone, decoder, &o, &model) != NEUTTS_OK ||
        neutts_voice_open(model, argv[3], argv[4], lang, &voice) != NEUTTS_OK) {
        fprintf(stderr, "bench_c: %s\n", neutts_last_error());
        return 1;
    }
    const double open_ms = ms_since(&t0);

    int failed = 0;
    for (int run = 0; run < runs; run++) {
        pass p = {.first_ms = -1};
        neutts_audio * audio = NULL;
        clock_gettime(CLOCK_MONOTONIC, &p.t0);
        const neutts_status s = neutts_synthesize_stream_ex(model, voice, text, lang, seed, NULL, on_audio, NULL, NULL, &p, &audio);
        const double total = ms_since(&p.t0);
        if (s != NEUTTS_OK) {
            failed++;
            printf("{\"impl\": \"c\", \"run\": %d, \"ok\": false, \"error\": \"%s\"}\n", run, neutts_last_error());
            continue;
        }
        const int words = neutts_audio_word_count(audio);
        double last_end = 0;
        if (words > 0) neutts_audio_word(audio, words - 1, NULL, NULL, &last_end);
        printf("{\"impl\": \"c\", \"run\": %d, \"ok\": true, \"first_audio_ms\": %.3f, \"engine_ms\": %.3f, \"wall_ms\": %.3f, "
               "\"seconds\": %.3f, \"last_word_end_s\": %.3f, \"words\": %d, \"pieces\": 1}\n",
               run, p.first_ms, total, total, (double) p.samples / NEUTTS_SAMPLE_RATE, last_end, words);
        neutts_audio_free(audio);
    }
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
#ifdef __APPLE__
    const long rss = u.ru_maxrss / 1024;
#else
    const long rss = u.ru_maxrss;
#endif
    printf("{\"impl\": \"c\", \"summary\": true, \"stub\": %s, \"runs\": %d, \"failed\": %d, \"open_ms\": %.3f, \"peak_rss_kb\": %ld}\n",
           strstr(neutts_version(), "stub") ? "true" : "false", runs, failed, open_ms, rss);
    neutts_voice_close(voice);
    neutts_model_close(model);
    return failed ? 1 : 0;
}
