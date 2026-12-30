/*
 * words_probe.c - speak one text through the upstream C API, streamed, and print what a caption track needs as JSON.
 *
 *   words_probe <backbone.gguf> <decoder.gguf> <neutts-data> <voice.mtv> <voice transcript> <lang> <text> <threads> <out.wav>
 *
 * The WAV and the words come from the same call, so they can't disagree. The JSON goes to standard output.
 *   words_probe --info        (no weights needed: the library's version, sample rate and telemetry state)
 *
 * It is BloodTTS's own file (not Neuphonic's) and uses only runtime/include/neutts.h, unmodified. It exists to
 * fix the shape of the data the Blood bindings (task 02) and the film (task 03) will read:
 *
 *   { "stub", "engine", "language", "sample_rate", "seconds", "first_audio_ms", "total_ms", "rtf", "cut_short",
 *     "text", "words": [ { "index", "text", "start_s", "end_s", "src_begin", "src_end" } ] }
 *
 * src_begin and src_end are byte offsets into "text" as written, so "$5" can be highlighted while "five" and
 * "dollars" are spoken. fixtures/stub/ has files of the same shape with "stub": true.
 */
#define _POSIX_C_SOURCE 200809L
#include "neutts.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    struct timespec start;
    double first_audio_ms;
    size_t samples, cap;
    float * pcm;
    int n_sources;
    size_t * begins;
    size_t * ends;
} probe;

static double ms_since(const struct timespec * t0) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0->tv_sec) * 1e3 + (t.tv_nsec - t0->tv_nsec) / 1e6;
}

static int on_audio(const float * samples, size_t n, void * user) {
    probe * p = (probe *) user;
    if (p->first_audio_ms < 0) p->first_audio_ms = ms_since(&p->start);
    if (p->samples + n > p->cap) {
        size_t cap = p->cap ? p->cap * 2 : (size_t) NEUTTS_SAMPLE_RATE * 16;
        while (cap < p->samples + n) cap *= 2;
        float * grown = (float *) realloc(p->pcm, cap * sizeof(float));
        if (!grown) return 0;
        p->pcm = grown;
        p->cap = cap;
    }
    memcpy(p->pcm + p->samples, samples, n * sizeof(float));
    p->samples += n;
    return 1;
}

static void on_sources(int n, const size_t * begins, const size_t * ends, void * user) {
    probe * p = (probe *) user;
    p->n_sources = n;
    p->begins = (size_t *) malloc(sizeof(size_t) * (size_t) (n > 0 ? n : 1));
    p->ends = (size_t *) malloc(sizeof(size_t) * (size_t) (n > 0 ? n : 1));
    if (!p->begins || !p->ends) { p->n_sources = 0; return; }
    memcpy(p->begins, begins, sizeof(size_t) * (size_t) n);
    memcpy(p->ends, ends, sizeof(size_t) * (size_t) n);
}

static void json_string(const char * s) {
    putchar('"');
    for (const unsigned char * c = (const unsigned char *) s; *c; c++) {
        if (*c == '"' || *c == '\\') { putchar('\\'); putchar(*c); }
        else if (*c < 0x20) printf("\\u%04x", *c);
        else putchar(*c);
    }
    putchar('"');
}

static void le(FILE * f, unsigned long v, int bytes) {
    for (int i = 0; i < bytes; i++) fputc((int) ((v >> (8 * i)) & 0xff), f);
}

/* Mono 16-bit WAV. Returns 1 if every byte was written. */
static int write_wav(const char * path, const float * pcm, size_t n) {
    FILE * f = fopen(path, "wb");
    if (!f) return 0;
    fputs("RIFF", f); le(f, 36 + n * 2, 4); fputs("WAVEfmt ", f); le(f, 16, 4); le(f, 1, 2); le(f, 1, 2);
    le(f, NEUTTS_SAMPLE_RATE, 4); le(f, NEUTTS_SAMPLE_RATE * 2, 4); le(f, 2, 2); le(f, 16, 2);
    fputs("data", f); le(f, n * 2, 4);
    for (size_t i = 0; i < n; i++) {
        float s = pcm[i] > 1 ? 1 : pcm[i] < -1 ? -1 : pcm[i];
        const long q = (long) (s * 32767.0f + (s < 0 ? -0.5f : 0.5f));
        le(f, (unsigned long) (q & 0xffff), 2);
    }
    const int ok = !ferror(f);
    return fclose(f) == 0 && ok;
}

static int fail(const char * what) {
    fprintf(stderr, "words_probe: %s: %s\n", what, neutts_last_error());
    return 1;
}

int main(int argc, char ** argv) {
    if (argc == 2 && strcmp(argv[1], "--info") == 0) {
        printf("neutts_version=%s sample_rate=%d neutts_telemetry_enabled=%d\n", neutts_version(), NEUTTS_SAMPLE_RATE,
               neutts_telemetry_enabled());
        return 0;
    }
    if (argc < 10) {
        fprintf(stderr, "usage: words_probe <backbone.gguf> <decoder.gguf> <neutts-data> <voice.mtv> "
                        "<voice transcript> <lang> <text> <threads> <out.wav>\n");
        return 2;
    }
    const char * lang = argv[6];
    const char * text = argv[7];

    neutts_options options = neutts_options_default();
    options.data_dir = argv[3];
    options.telemetry = 0;
    options.neural_engine = NEUTTS_NEURAL_ENGINE_OFF;
    options.n_threads = atoi(argv[8]);

    neutts_model * model = NULL;
    neutts_voice * voice = NULL;
    if (neutts_model_open(argv[1], argv[2], &options, &model) != NEUTTS_OK) return fail("model");
    if (!neutts_supports_language(model, lang)) { fprintf(stderr, "words_probe: no language %s\n", lang); return 1; }
    if (neutts_voice_open(model, argv[4], argv[5], lang, &voice) != NEUTTS_OK) return fail("voice");

    probe p;
    memset(&p, 0, sizeof p);
    p.first_audio_ms = -1;
    neutts_stream_options stream = neutts_stream_options_default();
    stream.sentences = 1; /* sentence by sentence: sooner first audio, and the 30 s limit is each sentence's */
    neutts_audio * audio = NULL;
    clock_gettime(CLOCK_MONOTONIC, &p.start);
    if (neutts_synthesize_stream_ex(model, voice, text, lang, 1, &stream, on_audio, on_sources, NULL, &p, &audio) !=
        NEUTTS_OK) {
        return fail("synthesis");
    }
    const double total_ms = ms_since(&p.start);
    if (p.samples == 0 || !write_wav(argv[9], p.pcm, p.samples)) {
        fprintf(stderr, "words_probe: no audio, or can't write %s\n", argv[9]);
        return 1;
    }
    const double seconds = (double) p.samples / NEUTTS_SAMPLE_RATE;

    printf("{\n  \"stub\": %s,\n  \"engine\": \"neutts %s\",\n  \"language\": ",
           strstr(neutts_version(), "stub") ? "true" : "false", neutts_version());
    json_string(lang);
    printf(",\n  \"sample_rate\": %d,\n  \"seconds\": %.3f,\n  \"first_audio_ms\": %.1f,\n  \"total_ms\": %.1f,\n"
           "  \"rtf\": %.3f,\n  \"cut_short\": %s,\n  \"text\": ",
           NEUTTS_SAMPLE_RATE, seconds, p.first_audio_ms, total_ms, seconds > 0 ? total_ms / 1000 / seconds : 0,
           neutts_audio_cut_short(audio) ? "true" : "false");
    json_string(text);
    printf(",\n  \"words\": [");
    const int n = neutts_audio_word_count(audio);
    for (int i = 0; i < n; i++) {
        const char * w = "";
        double a = 0, b = 0;
        size_t sb = 0, se = 0;
        if (neutts_audio_word(audio, i, &w, &a, &b) != NEUTTS_OK) return fail("word");
        if (i < p.n_sources) { sb = p.begins[i]; se = p.ends[i]; }
        else if (neutts_audio_word_source(model, audio, i, &sb, &se) != NEUTTS_OK) { sb = 0; se = 0; }
        printf("%s\n    {\"index\": %d, \"text\": ", i ? "," : "", i);
        json_string(w);
        printf(", \"start_s\": %.3f, \"end_s\": %.3f, \"src_begin\": %zu, \"src_end\": %zu}", a, b, sb, se);
    }
    printf("\n  ]\n}\n");

    free(p.pcm);
    free(p.begins);
    free(p.ends);
    neutts_audio_free(audio);
    neutts_voice_close(voice);
    neutts_model_close(model);
    return 0;
}
