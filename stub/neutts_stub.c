/*
 * neutts_stub.c - a stand-in for libneutts, for building and testing BloodTTS without the gated weights.
 *
 * It implements the part of upstream's neutts.h that BloodTTS calls, against that header unmodified. It is NOT a
 * speech model and contains no Neuphonic code: each word becomes a short tone, and word times follow a fixed rule
 * (0.09 s plus 0.055 s per letter, pauses at punctuation). Its version text contains "stub", and every file
 * BloodTTS writes from it says so. It keeps upstream's contract where tests depend on it: one sentence or a whole
 * text, a 30 s limit per call, a callback that can stop the stream, the same seed giving the same audio.
 *
 * Stub "model files" are small text files that start with BLOODTTS-STUB-MODEL (scripts/make-stub-models.sh).
 * Real weights are refused here, and stub files are refused by the real library, so the two can't be confused.
 *
 * BLOODTTS_STUB_RTF=<x> makes it sleep x seconds per second of audio, to act like a model that takes time.
 * BloodTTS's own file (MIT).
 */
#define _POSIX_C_SOURCE 200809L
#include "neutts.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RATE NEUTTS_SAMPLE_RATE
#define LEAD_S 0.12
#define PER_CHAR_S 0.055
#define WORD_MIN_S 0.09
#define GAP_S 0.035
#define SENTENCE_GAP_S 0.32
#define CLAUSE_GAP_S 0.14
#define TAIL_S 0.2
#define LIMIT_S 30.0
#define CHUNK (RATE * 80 / 1000) /* 80 ms, the real model's frame */
#define MAGIC "BLOODTTS-STUB-MODEL"

struct neutts_model { int threads; double rtf; };
struct neutts_voice { unsigned pitch; };
typedef struct { char * text; double start_s, end_s; size_t begin, end; } word;
struct neutts_audio { float * pcm; size_t n; word * words; int n_words; int cut_short; };

static _Thread_local char g_err[512];
static neutts_status fail(neutts_status s, const char * fmt, const char * arg) {
    snprintf(g_err, sizeof g_err, fmt, arg);
    return s;
}

const char * neutts_version(void) { return "2.1.0-stub (BloodTTS stand-in: tones, not speech)"; }
const char * neutts_last_error(void) { return g_err; }
int          neutts_telemetry_enabled(void) { return 0; }

neutts_options neutts_options_default(void) {
    neutts_options o;
    memset(&o, 0, sizeof o);
    return o;
}

neutts_stream_options neutts_stream_options_default(void) {
    neutts_stream_options o;
    memset(&o, 0, sizeof o);
    return o;
}

static neutts_status check_file(const char * path, const char * what) {
    char head[sizeof MAGIC] = "";
    FILE * f = path ? fopen(path, "rb") : NULL;
    if (!f) return fail(NEUTTS_ERR_NOT_FOUND, what[0] == 'b' ? "no backbone at %s" : "no decoder at %s", path ? path : "");
    const size_t n = fread(head, 1, sizeof MAGIC - 1, f);
    fclose(f);
    if (n != sizeof MAGIC - 1 || memcmp(head, MAGIC, sizeof MAGIC - 1) != 0) {
        return fail(NEUTTS_ERR_INVALID_MODEL,
                    "%s is not a stub model file: this build has the stand-in engine, not Neuphonic's library", path);
    }
    return NEUTTS_OK;
}

neutts_status neutts_model_open(const char * backbone_path, const char * decoder_path, const neutts_options * options,
                                neutts_model ** out_model) {
    if (!out_model) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no place for the model");
    *out_model = NULL;
    neutts_status s = check_file(backbone_path, "backbone");
    if (s == NEUTTS_OK) s = check_file(decoder_path, "decoder");
    if (s != NEUTTS_OK) return s;
    neutts_model * m = (neutts_model *) calloc(1, sizeof *m);
    if (!m) return fail(NEUTTS_ERR_OUT_OF_MEMORY, "%s", "out of memory");
    m->threads = options ? options->n_threads : 0;
    const char * rtf = getenv("BLOODTTS_STUB_RTF");
    m->rtf = rtf ? atof(rtf) : 0;
    if (!(m->rtf >= 0 && m->rtf <= 10)) m->rtf = 0;
    *out_model = m;
    return NEUTTS_OK;
}

void neutts_model_close(neutts_model * model) { free(model); }

int neutts_supports_language(const neutts_model * model, const char * language) {
    static const char * const langs[] = {"en", "en-GB", "fr", "de", "es", "pt", "it", "ko", "zh", "tr"};
    if (!model || !language) return 0;
    for (size_t i = 0; i < sizeof langs / sizeof *langs; i++) {
        if (strcmp(language, langs[i]) == 0) return 1;
    }
    return 0;
}

neutts_status neutts_voice_open(neutts_model * model, const char * voice_path, const char * transcript,
                                const char * language, neutts_voice ** out_voice) {
    if (!model || !out_voice) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no model");
    *out_voice = NULL;
    if (!neutts_supports_language(model, language ? language : "")) {
        return fail(NEUTTS_ERR_UNSUPPORTED_LANGUAGE, "language '%s' isn't one of the model's", language ? language : "");
    }
    FILE * f = voice_path ? fopen(voice_path, "rb") : NULL;
    if (!f) return fail(NEUTTS_ERR_NOT_FOUND, "no voice at %s", voice_path ? voice_path : "");
    unsigned pitch = 0;
    for (int c; (c = fgetc(f)) != EOF && pitch < 100000;) pitch += (unsigned) c;
    fclose(f);
    if (!transcript || !*transcript) return fail(NEUTTS_ERR_INVALID_VOICE, "%s", "a voice needs the transcript of its recording");
    neutts_voice * v = (neutts_voice *) calloc(1, sizeof *v);
    if (!v) return fail(NEUTTS_ERR_OUT_OF_MEMORY, "%s", "out of memory");
    v->pitch = pitch % 40;
    *out_voice = v;
    return NEUTTS_OK;
}

void neutts_voice_close(neutts_voice * voice) { free(voice); }

/* A stand-in voice file: a line saying so, and a number from the recording. It keeps upstream's limits on the input. */
neutts_status neutts_voice_create_ex(neutts_model * model, const char * encoder_path, const float * samples, size_t n_samples,
                                     int sample_rate, const char * transcript, const char * language, const char * out_path,
                                     uint32_t * out_warnings) {
    if (out_warnings) *out_warnings = 0;
    if (!model || !samples || !out_path) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no model, recording or place to write");
    if (!neutts_supports_language(model, language ? language : "")) {
        return fail(NEUTTS_ERR_UNSUPPORTED_LANGUAGE, "language '%s' isn't one of the model's", language ? language : "");
    }
    const neutts_status s = check_file(encoder_path, "voice encoder");
    if (s != NEUTTS_OK) return s;
    if (sample_rate < 8000 || sample_rate > 192000) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "the sample rate must be 8000 to 192000 Hz");
    if (!transcript || !*transcript) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "a voice needs the transcript of its recording");
    const double seconds = (double) n_samples / sample_rate;
    if (seconds > 20) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "the recording is over 20 s");
    double loud = 0;
    for (size_t i = 0; i < n_samples; i++) loud += fabs(samples[i]);
    if (loud == 0) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no speech in the recording");
    FILE * f = fopen(out_path, "wb");
    if (!f) return fail(NEUTTS_ERR_NOT_FOUND, "can't write %s", out_path);
    fprintf(f, "BLOODTTS-STUB-VOICE\n%.3f\n", loud / (double) n_samples);
    fclose(f);
    if (out_warnings && seconds < 3) *out_warnings = NEUTTS_VOICE_WARN_SHORT;
    return NEUTTS_OK;
}

static int is_space(unsigned char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r'; }
static int is_mark(unsigned char c) { return c < 0x80 && strchr(".,;:!?\"()[]", c) != NULL; }

/* The words of text[from, to): spoken text, byte range, and the pause after each. Returns how many, or -1. */
static int plan(const char * text, size_t from, size_t to, double t0, word ** out, double * out_end) {
    int n = 0, cap = 0;
    word * ws = NULL;
    double t = t0;
    size_t i = from;
    while (i < to) {
        while (i < to && is_space((unsigned char) text[i])) i++;
        size_t a = i;
        while (i < to && !is_space((unsigned char) text[i])) i++;
        size_t b = i;
        if (a == b) break;
        const unsigned char last = (unsigned char) text[b - 1];
        while (a < b && is_mark((unsigned char) text[a])) a++;
        while (b > a && is_mark((unsigned char) text[b - 1])) b--;
        if (b > a) {
            int letters = 0;
            for (size_t k = a; k < b; k++) {
                const unsigned char c = (unsigned char) text[k];
                if ((c & 0xC0) == 0x80) continue; /* a continuation byte: same letter */
                letters += c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            }
            if (n == cap) {
                cap = cap ? cap * 2 : 32;
                word * grown = (word *) realloc(ws, (size_t) cap * sizeof *ws);
                if (!grown) { free(ws); return -1; }
                ws = grown;
            }
            const double dur = WORD_MIN_S + PER_CHAR_S * letters;
            ws[n].text = (char *) malloc(b - a + 1);
            if (!ws[n].text) { free(ws); return -1; }
            memcpy(ws[n].text, text + a, b - a);
            ws[n].text[b - a] = 0;
            ws[n].begin = a;
            ws[n].end = b;
            ws[n].start_s = t;
            ws[n].end_s = t + dur;
            t += dur + GAP_S;
            n++;
        }
        if (last == '.' || last == '!' || last == '?') t += SENTENCE_GAP_S;
        else if (last == ',' || last == ';' || last == ':') t += CLAUSE_GAP_S;
    }
    *out = ws;
    *out_end = t;
    return n;
}

static size_t sentence_end(const char * text, size_t from, size_t len) {
    for (size_t i = from; i < len; i++) {
        const char c = text[i];
        if ((c == '.' || c == '!' || c == '?') && (i + 1 == len || is_space((unsigned char) text[i + 1]))) return i + 1;
    }
    return len;
}

neutts_status neutts_synthesize_stream_ex(neutts_model * model, const neutts_voice * voice, const char * text,
                                          const char * language, uint64_t seed, const neutts_stream_options * options,
                                          neutts_audio_callback on_audio, neutts_sources_callback on_sources,
                                          neutts_word_callback on_word, void * user, neutts_audio ** out_audio) {
    if (out_audio) *out_audio = NULL;
    if (!model || !voice || !text) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no model, voice or text");
    if (!neutts_supports_language(model, language ? language : "")) {
        return fail(NEUTTS_ERR_UNSUPPORTED_LANGUAGE, "language '%s' isn't one of the model's", language ? language : "");
    }
    const size_t len = strlen(text);
    const int by_sentence = options && options->sentences;
    neutts_audio * au = (neutts_audio *) calloc(1, sizeof *au);
    if (!au) return fail(NEUTTS_ERR_OUT_OF_MEMORY, "%s", "out of memory");

    int stopped = 0, told_sources = 0, said = 0;
    double offset = 0;
    size_t from = 0;
    while (from < len && !stopped) {
        const size_t to = by_sentence ? sentence_end(text, from, len) : len;
        word * ws = NULL;
        double end = 0;
        const int n = plan(text, from, to, LEAD_S, &ws, &end);
        if (n < 0) { neutts_audio_free(au); return fail(NEUTTS_ERR_OUT_OF_MEMORY, "%s", "out of memory"); }
        from = to;
        if (n == 0) { free(ws); continue; }
        double seconds = end - GAP_S + TAIL_S;
        if (seconds > LIMIT_S * 1.2) { /* clearly too long: refused, as upstream refuses it */
            for (int i = 0; i < n; i++) free(ws[i].text);
            free(ws);
            if (said) break; /* the sentences before it were spoken */
            neutts_audio_free(au);
            return fail(NEUTTS_ERR_INVALID_ARG, "%s", "the text would take longer than 30 s: split it");
        }
        int keep = n;
        if (seconds > LIMIT_S) {
            seconds = LIMIT_S;
            au->cut_short = 1;
            while (keep > 0 && ws[keep - 1].end_s > LIMIT_S) keep--;
        }
        const size_t count = (size_t) (seconds * RATE + 0.5);
        float * grown = (float *) realloc(au->pcm, (au->n + count) * sizeof(float));
        word *  wgrown = (word *) realloc(au->words, (size_t) (au->n_words + keep + 1) * sizeof(word));
        if (!grown || !wgrown) {
            if (grown) au->pcm = grown;
            if (wgrown) au->words = wgrown;
            for (int i = 0; i < n; i++) free(ws[i].text);
            free(ws);
            neutts_audio_free(au);
            return fail(NEUTTS_ERR_OUT_OF_MEMORY, "%s", "out of memory");
        }
        au->pcm = grown;
        au->words = wgrown;
        float * pcm = au->pcm + au->n;
        memset(pcm, 0, count * sizeof(float));
        for (int i = 0; i < keep; i++) {
            const size_t a = (size_t) (ws[i].start_s * RATE), b = (size_t) (ws[i].end_s * RATE) < count ? (size_t) (ws[i].end_s * RATE) : count;
            unsigned sum = 0;
            for (const unsigned char * c = (const unsigned char *) ws[i].text; *c; c++) sum += *c;
            const double freq = 180.0 + 37.0 * (sum % 13) + voice->pitch + (double) (seed % 7);
            const size_t fade = (size_t) (0.012 * RATE);
            for (size_t k = a; k < b; k++) {
                double env = 1.0;
                if (k - a < fade) env = (double) (k - a) / (double) fade;
                if (b - 1 - k < fade && (double) (b - 1 - k) / (double) fade < env) env = (double) (b - 1 - k) / (double) fade;
                pcm[k] = (float) (0.25 * env * sin(2 * 3.14159265358979323846 * freq * (double) (k - a) / RATE));
            }
        }
        const int first_word = au->n_words;
        for (int i = 0; i < n; i++) {
            if (i < keep) {
                ws[i].start_s += offset;
                ws[i].end_s += offset;
                au->words[au->n_words++] = ws[i];
            } else {
                free(ws[i].text);
            }
        }
        free(ws);

        int next_word = first_word;
        for (size_t at = 0; at < count && !stopped; at += CHUNK) {
            const size_t piece = count - at < CHUNK ? count - at : CHUNK;
            if (model->rtf > 0) {
                const double s = model->rtf * (double) piece / RATE;
                struct timespec nap = {(time_t) s, (long) ((s - (double) (time_t) s) * 1e9)};
                nanosleep(&nap, NULL);
            }
            if (on_audio && !on_audio(pcm + at, piece, user)) stopped = 1;
            if (!told_sources && on_sources && !by_sentence && !stopped) {
                size_t * b = (size_t *) malloc((size_t) (keep + 1) * sizeof(size_t) * 2);
                if (b) {
                    for (int i = 0; i < keep; i++) { b[i] = au->words[first_word + i].begin; b[keep + i] = au->words[first_word + i].end; }
                    on_sources(keep, b, b + keep, user);
                    free(b);
                }
                told_sources = 1;
            }
            const double heard = offset + (double) (at + piece) / RATE;
            while (on_word && !stopped && next_word < au->n_words && au->words[next_word].end_s <= heard) {
                const word * w = &au->words[next_word];
                on_word(next_word, w->text, w->start_s, w->end_s, user);
                next_word++;
            }
            if (stopped) { /* keep what was heard */
                au->n += at + piece;
                while (au->n_words > first_word && au->words[au->n_words - 1].end_s > heard) free(au->words[--au->n_words].text);
            }
        }
        if (!stopped) au->n += count;
        offset = (double) au->n / RATE;
        said = 1;
        if (au->cut_short) break;
    }
    if (!said && !stopped) {
        neutts_audio_free(au);
        return fail(NEUTTS_ERR_INVALID_ARG, "%s", "the text has no words");
    }
    if (out_audio) *out_audio = au;
    else neutts_audio_free(au);
    return NEUTTS_OK;
}

neutts_status neutts_synthesize(neutts_model * model, const neutts_voice * voice, const char * text,
                                const char * language, uint64_t seed, neutts_audio ** out_audio) {
    return neutts_synthesize_stream_ex(model, voice, text, language, seed, NULL, NULL, NULL, NULL, NULL, out_audio);
}

const float * neutts_audio_samples(const neutts_audio * audio, size_t * out_n_samples) {
    if (out_n_samples) *out_n_samples = audio ? audio->n : 0;
    return audio ? audio->pcm : NULL;
}

int            neutts_audio_cut_short(const neutts_audio * audio) { return audio ? audio->cut_short : 0; }
neutts_compute neutts_audio_compute(const neutts_audio * audio) { (void) audio; return NEUTTS_COMPUTE_CPU; }
int            neutts_audio_word_count(const neutts_audio * audio) { return audio ? audio->n_words : 0; }

neutts_status neutts_audio_word(const neutts_audio * audio, int index, const char ** out_text, double * out_start_s,
                                double * out_end_s) {
    if (!audio || index < 0 || index >= audio->n_words) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no such word");
    if (out_text) *out_text = audio->words[index].text;
    if (out_start_s) *out_start_s = audio->words[index].start_s;
    if (out_end_s) *out_end_s = audio->words[index].end_s;
    return NEUTTS_OK;
}

neutts_status neutts_audio_word_source(neutts_model * model, const neutts_audio * audio, int index, size_t * out_begin,
                                       size_t * out_end) {
    if (!model || !audio || index < 0 || index >= audio->n_words) return fail(NEUTTS_ERR_INVALID_ARG, "%s", "no such word");
    if (out_begin) *out_begin = audio->words[index].begin;
    if (out_end) *out_end = audio->words[index].end;
    return NEUTTS_OK;
}

void neutts_audio_free(neutts_audio * audio) {
    if (!audio) return;
    for (int i = 0; i < audio->n_words; i++) free(audio->words[i].text);
    free(audio->words);
    free(audio->pcm);
    free(audio);
}
