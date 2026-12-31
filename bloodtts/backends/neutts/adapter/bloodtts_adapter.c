/* bloodtts_adapter.c - see bloodtts_adapter.h. BloodTTS's own file (MIT); uses upstream's neutts.h unmodified. */
#define _POSIX_C_SOURCE 200809L
#include "bloodtts_adapter.h"

#include "neutts.h"

#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#define SLOTS 256
#define MAX_TEXT_BYTES 16000                              /* upstream takes 2,000 characters; this is a hard stop */
#define MAX_SAMPLES ((size_t) BTTS_SAMPLE_RATE * 60 * 30) /* 30 minutes in one job is a mistake, not a request */

enum { KIND_MODEL = 1, KIND_VOICE = 2, KIND_JOB = 3 };

typedef struct {
    neutts_model *  m;
    pthread_mutex_t call; /* upstream: calls on one model run one at a time */
    atomic_int      refs;
} Model;

typedef struct {
    neutts_voice * v;
    Model *        model;
    atomic_int     refs;
} Voice;

typedef struct {
    char * text;
    double start_s, end_s;
    size_t src_begin, src_end;
} Word;

typedef struct {
    Model *         model;
    Voice *         voice;
    char *          text;
    char            lang[16];
    uint64_t        seed;
    int             sentences;
    pthread_t       thread;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    float *         pcm;
    size_t          n, cap, read;
    int             state;
    atomic_int      cancel;
    int             joined;
    char            error[512];
    Word *          words;
    int             n_words;
    int             cut_short;
    double          first_ms, total_ms;
    struct timespec t0;
} Job;

/* ---- handles: kind, generation and slot packed in 64 bits, so a closed or foreign handle never becomes a pointer */
typedef struct {
    void *   p;
    uint32_t gen;
} Slot;
static Slot            g_slots[4][SLOTS];
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static _Thread_local char g_err[512];

static void set_err(const char * what, const char * why) {
    snprintf(g_err, sizeof g_err, "%s%s%s", what, why && *why ? ": " : "", why ? why : "");
}

static uint64_t handle_new(int kind, void * p) {
    uint64_t h = 0;
    pthread_mutex_lock(&g_mu);
    for (int i = 0; i < SLOTS; i++) {
        if (!g_slots[kind][i].p) {
            g_slots[kind][i].p = p;
            g_slots[kind][i].gen = (g_slots[kind][i].gen + 1) & 0xffffff;
            if (!g_slots[kind][i].gen) g_slots[kind][i].gen = 1;
            h = ((uint64_t) kind << 56) | ((uint64_t) g_slots[kind][i].gen << 16) | (uint64_t) i;
            break;
        }
    }
    pthread_mutex_unlock(&g_mu);
    return h;
}

/* The object behind a handle, or NULL. take: also empty the slot (the handle is dead from now on). */
static void * handle_get(int kind, uint64_t h, int take) {
    void * p = NULL;
    const int      k = (int) (h >> 56);
    const uint32_t gen = (uint32_t) ((h >> 16) & 0xffffff);
    const uint32_t i = (uint32_t) (h & 0xffff);
    if (k != kind || i >= SLOTS) return NULL;
    pthread_mutex_lock(&g_mu);
    if (g_slots[kind][i].p && g_slots[kind][i].gen == gen) {
        p = g_slots[kind][i].p;
        if (take) g_slots[kind][i].p = NULL;
    }
    pthread_mutex_unlock(&g_mu);
    return p;
}

int32_t btts_live(int32_t kind) {
    int n = 0;
    if (kind < 1 || kind > 3) return -1;
    pthread_mutex_lock(&g_mu);
    for (int i = 0; i < SLOTS; i++) n += g_slots[kind][i].p != NULL;
    pthread_mutex_unlock(&g_mu);
    return n;
}

static char * dup_text(const uint8_t * s, size_t n) {
    char * out = (char *) malloc(n + 1);
    if (!out) return NULL;
    if (n) memcpy(out, s, n);
    out[n] = 0;
    return out;
}

static size_t put(const char * s, uint8_t * out, size_t cap) {
    size_t n = strlen(s);
    if (n > cap) n = cap;
    if (n && out) memcpy(out, s, n);
    return n;
}

static double ms_since(const struct timespec * t0) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double) (t.tv_sec - t0->tv_sec) * 1e3 + (double) (t.tv_nsec - t0->tv_nsec) / 1e6;
}

/* ---- lifetimes: a voice holds its model, a job holds both; each goes when its last holder lets go */
static void model_unref(Model * m) {
    if (atomic_fetch_sub(&m->refs, 1) != 1) return;
    neutts_model_close(m->m);
    pthread_mutex_destroy(&m->call);
    free(m);
}

static void voice_unref(Voice * v) {
    if (atomic_fetch_sub(&v->refs, 1) != 1) return;
    pthread_mutex_lock(&v->model->call);
    neutts_voice_close(v->v); /* upstream: close a model's voices before the model */
    pthread_mutex_unlock(&v->model->call);
    model_unref(v->model);
    free(v);
}

int64_t btts_peak_rss_kb(void) {
    struct rusage u;
    if (getrusage(RUSAGE_SELF, &u) != 0) return 0;
#ifdef __APPLE__
    return (int64_t) u.ru_maxrss / 1024; /* bytes on macOS */
#else
    return (int64_t) u.ru_maxrss;        /* kilobytes on Linux */
#endif
}

void btts_quiet_pipes(void) { signal(SIGPIPE, SIG_IGN); }

int32_t btts_input_waiting(void) {
    struct pollfd in = { .fd = 0, .events = POLLIN };
    return poll(&in, 1, 0) > 0 && (in.revents & POLLIN);
}

size_t btts_version(uint8_t * out, size_t cap) { return put(neutts_version(), out, cap); }

int32_t btts_engine_is_stub(void) { return strstr(neutts_version(), "stub") != NULL; }

size_t btts_error(uint8_t * out, size_t cap) { return put(g_err, out, cap); }

uint64_t btts_open(const uint8_t * backbone, size_t backbone_len, const uint8_t * decoder, size_t decoder_len,
                   const uint8_t * data_dir, size_t data_dir_len, int32_t threads) {
    g_err[0] = 0;
    char * b = dup_text(backbone, backbone_len);
    char * d = dup_text(decoder, decoder_len);
    char * dir = data_dir_len ? dup_text(data_dir, data_dir_len) : NULL;
    Model * m = (Model *) calloc(1, sizeof *m);
    uint64_t h = 0;
    if (!b || !d || !m || (data_dir_len && !dir)) {
        set_err("open", "out of memory");
    } else {
        neutts_options o = neutts_options_default();
        o.n_threads = threads;
        o.data_dir = dir;
        o.telemetry = 0;                              /* never report usage */
        o.neural_engine = NEUTTS_NEURAL_ENGINE_OFF;   /* CPU only: the same path on every machine */
        if (neutts_model_open(b, d, &o, &m->m) != NEUTTS_OK) {
            set_err("model", neutts_last_error());
        } else {
            pthread_mutex_init(&m->call, NULL);
            atomic_store(&m->refs, 1);
            h = handle_new(KIND_MODEL, m);
            if (!h) {
                set_err("open", "too many models are open");
                neutts_model_close(m->m);
                pthread_mutex_destroy(&m->call);
            }
        }
    }
    if (!h) free(m);
    free(b);
    free(d);
    free(dir);
    return h;
}

void btts_close(uint64_t model) {
    Model * m = (Model *) handle_get(KIND_MODEL, model, 1);
    if (m) model_unref(m);
}

int32_t btts_supports(uint64_t model, const uint8_t * lang, size_t lang_len) {
    Model * m = (Model *) handle_get(KIND_MODEL, model, 0);
    char l[16];
    if (!m || lang_len >= sizeof l) return 0;
    memcpy(l, lang, lang_len);
    l[lang_len] = 0;
    return neutts_supports_language(m->m, l) ? 1 : 0;
}

uint64_t btts_voice_open(uint64_t model, const uint8_t * path, size_t path_len, const uint8_t * transcript,
                         size_t transcript_len, const uint8_t * lang, size_t lang_len) {
    g_err[0] = 0;
    Model * m = (Model *) handle_get(KIND_MODEL, model, 0);
    if (!m) {
        set_err("voice", "the model handle is not open");
        return 0;
    }
    char * p = dup_text(path, path_len);
    char * t = dup_text(transcript, transcript_len);
    char * l = dup_text(lang, lang_len);
    Voice * v = (Voice *) calloc(1, sizeof *v);
    uint64_t h = 0;
    if (!p || !t || !l || !v) {
        set_err("voice", "out of memory");
    } else {
        pthread_mutex_lock(&m->call);
        const neutts_status s = neutts_voice_open(m->m, p, t, l, &v->v);
        if (s != NEUTTS_OK) set_err("voice", neutts_last_error());
        pthread_mutex_unlock(&m->call);
        if (s == NEUTTS_OK) {
            v->model = m;
            atomic_fetch_add(&m->refs, 1);
            atomic_store(&v->refs, 1);
            h = handle_new(KIND_VOICE, v);
            if (!h) {
                set_err("voice", "too many voices are open");
                voice_unref(v);
                v = NULL;
            }
        }
    }
    if (!h) free(v);
    free(p);
    free(t);
    free(l);
    return h;
}

void btts_voice_close(uint64_t voice) {
    Voice * v = (Voice *) handle_get(KIND_VOICE, voice, 1);
    if (v) voice_unref(v);
}

int32_t btts_voice_create(uint64_t model, const uint8_t * encoder, size_t encoder_len, const float * samples,
                          size_t n_samples, int32_t rate, const uint8_t * transcript, size_t transcript_len,
                          const uint8_t * lang, size_t lang_len, const uint8_t * out_path, size_t out_path_len) {
    _Static_assert(BTTS_VOICE_SHORT == NEUTTS_VOICE_WARN_SHORT && BTTS_VOICE_LONG == NEUTTS_VOICE_WARN_LONG &&
                       BTTS_VOICE_EDGE_NOISE == NEUTTS_VOICE_WARN_EDGE_NOISE && BTTS_VOICE_TIMING == NEUTTS_VOICE_WARN_TIMING &&
                       BTTS_VOICE_TRANSCRIPT == NEUTTS_VOICE_WARN_TRANSCRIPT && BTTS_VOICE_NOISY == NEUTTS_VOICE_WARN_NOISY &&
                       BTTS_VOICE_PHONE == NEUTTS_VOICE_WARN_PHONE && BTTS_VOICE_ECHO == NEUTTS_VOICE_WARN_ECHO,
                   "the BTTS_VOICE_ bits are upstream's");
    g_err[0] = 0;
    Model * m = (Model *) handle_get(KIND_MODEL, model, 0);
    if (!m || !samples || n_samples == 0 || transcript_len == 0) {
        set_err("new voice", !m ? "the model handle is not open" : transcript_len == 0 ? "it needs the words of the recording" : "the recording is empty");
        return -1;
    }
    char * e = dup_text(encoder, encoder_len);
    char * t = dup_text(transcript, transcript_len);
    char * l = dup_text(lang, lang_len);
    char * o = dup_text(out_path, out_path_len);
    int32_t r = -1;
    if (!e || !t || !l || !o) {
        set_err("new voice", "out of memory");
    } else {
        uint32_t bits = 0;
        pthread_mutex_lock(&m->call);
        if (neutts_voice_create_ex(m->m, e, samples, n_samples, rate, t, l, o, &bits) == NEUTTS_OK) r = (int32_t) (bits & 0x7fffffff);
        else set_err("new voice", neutts_last_error());
        pthread_mutex_unlock(&m->call);
    }
    free(e);
    free(t);
    free(l);
    free(o);
    return r;
}

/* ---- the job thread */
static int on_audio(const float * samples, size_t n, void * user) {
    Job * j = (Job *) user;
    int keep = 1;
    pthread_mutex_lock(&j->mu);
    if (j->first_ms < 0) j->first_ms = ms_since(&j->t0);
    if (j->n + n > MAX_SAMPLES) {
        snprintf(j->error, sizeof j->error, "the audio passed 30 minutes: split the script");
        keep = 0;
    } else {
        if (j->n + n > j->cap) {
            size_t  cap = j->cap ? j->cap * 2 : (size_t) BTTS_SAMPLE_RATE * 8;
            while (cap < j->n + n) cap *= 2;
            float * grown = (float *) realloc(j->pcm, cap * sizeof(float));
            if (!grown) {
                snprintf(j->error, sizeof j->error, "out of memory for audio");
                keep = 0;
            } else {
                j->pcm = grown;
                j->cap = cap;
            }
        }
        if (keep) {
            memcpy(j->pcm + j->n, samples, n * sizeof(float));
            j->n += n;
        }
    }
    pthread_cond_broadcast(&j->cv);
    pthread_mutex_unlock(&j->mu);
    return keep && !atomic_load(&j->cancel);
}

static void * job_main(void * arg) {
    Job * j = (Job *) arg;
    neutts_audio * audio = NULL;
    int state = BTTS_DONE;
    char why[512] = "";

    pthread_mutex_lock(&j->model->call);
    clock_gettime(CLOCK_MONOTONIC, &j->t0);
    neutts_status s = NEUTTS_OK;
    if (atomic_load(&j->cancel)) {
        state = BTTS_CANCELLED;
    } else {
        neutts_stream_options o = neutts_stream_options_default();
        o.sentences = j->sentences ? 1 : 0;
        s = neutts_synthesize_stream_ex(j->model->m, j->voice->v, j->text, j->lang, j->seed, &o, on_audio, NULL, NULL,
                                        j, &audio);
        if (s != NEUTTS_OK) {
            state = BTTS_FAILED;
            snprintf(why, sizeof why, "synthesis: %s", neutts_last_error());
        } else if (atomic_load(&j->cancel)) {
            state = BTTS_CANCELLED;
        }
    }
    const double total = ms_since(&j->t0);

    /* Words and where they are in the text: read while this thread still has the model. */
    Word * words = NULL;
    int n_words = 0, cut = 0;
    if (audio && state == BTTS_DONE) {
        cut = neutts_audio_cut_short(audio);
        const int n = neutts_audio_word_count(audio);
        if (n > 0) words = (Word *) calloc((size_t) n, sizeof(Word));
        for (int i = 0; words && i < n; i++) {
            const char * t = "";
            if (neutts_audio_word(audio, i, &t, &words[i].start_s, &words[i].end_s) != NEUTTS_OK) break;
            words[i].text = dup_text((const uint8_t *) t, strlen(t));
            if (!words[i].text) break;
            if (neutts_audio_word_source(j->model->m, audio, i, &words[i].src_begin, &words[i].src_end) != NEUTTS_OK) {
                words[i].src_begin = words[i].src_end = 0;
            }
            n_words = i + 1;
        }
    }
    if (audio) neutts_audio_free(audio);
    pthread_mutex_unlock(&j->model->call);

    pthread_mutex_lock(&j->mu);
    if (j->error[0]) state = BTTS_FAILED;       /* on_audio stopped it for a reason of its own */
    else if (why[0]) memcpy(j->error, why, sizeof why);
    j->words = words;
    j->n_words = n_words;
    j->cut_short = cut;
    j->total_ms = total;
    j->state = state;
    pthread_cond_broadcast(&j->cv);
    pthread_mutex_unlock(&j->mu);
    return NULL;
}

uint64_t btts_start(uint64_t model, uint64_t voice, const uint8_t * text, size_t text_len, const uint8_t * lang,
                    size_t lang_len, uint64_t seed, int32_t sentences) {
    g_err[0] = 0;
    Model * m = (Model *) handle_get(KIND_MODEL, model, 0);
    Voice * v = (Voice *) handle_get(KIND_VOICE, voice, 0);
    if (!m || !v) {
        set_err("speak", !m ? "the model handle is not open" : "the voice handle is not open");
        return 0;
    }
    if (v->model != m) {
        set_err("speak", "this voice was opened with another model");
        return 0;
    }
    if (text_len == 0 || text_len > MAX_TEXT_BYTES || lang_len == 0 || lang_len >= sizeof(((Job *) 0)->lang)) {
        set_err("speak", text_len == 0 ? "no text" : text_len > MAX_TEXT_BYTES ? "the text is too long for one call"
                                                                                : "bad language code");
        return 0;
    }
    if (memchr(text, 0, text_len)) {
        set_err("speak", "the text has a zero byte in it");
        return 0;
    }
    Job * j = (Job *) calloc(1, sizeof *j);
    if (!j || !(j->text = dup_text(text, text_len))) {
        free(j);
        set_err("speak", "out of memory");
        return 0;
    }
    memcpy(j->lang, lang, lang_len);
    j->seed = seed;
    j->sentences = sentences;
    j->first_ms = -1;
    j->state = BTTS_RUNNING;
    j->model = m;
    j->voice = v;
    atomic_fetch_add(&m->refs, 1);
    atomic_fetch_add(&v->refs, 1);
    pthread_mutex_init(&j->mu, NULL);
    pthread_cond_init(&j->cv, NULL);
    const uint64_t h = handle_new(KIND_JOB, j);
    if (!h || pthread_create(&j->thread, NULL, job_main, j) != 0) {
        set_err("speak", h ? "can't start a thread" : "too many jobs are open");
        if (h) handle_get(KIND_JOB, h, 1);
        voice_unref(v);
        model_unref(m);
        pthread_cond_destroy(&j->cv);
        pthread_mutex_destroy(&j->mu);
        free(j->text);
        free(j);
        return 0;
    }
    return h;
}

int64_t btts_read(uint64_t job, float * out, size_t cap) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 0);
    if (!j) return -1;
    if (!out || cap == 0) return 0;
    pthread_mutex_lock(&j->mu);
    while (j->read == j->n && j->state == BTTS_RUNNING) pthread_cond_wait(&j->cv, &j->mu);
    size_t n = j->n - j->read;
    if (n > cap) n = cap;
    if (n) memcpy(out, j->pcm + j->read, n * sizeof(float));
    j->read += n;
    pthread_mutex_unlock(&j->mu);
    return (int64_t) n;
}

void btts_cancel(uint64_t job) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 0);
    if (j) atomic_store(&j->cancel, 1);
}

int32_t btts_state(uint64_t job) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 0);
    if (!j) return -1;
    pthread_mutex_lock(&j->mu);
    const int s = j->state;
    pthread_mutex_unlock(&j->mu);
    return s;
}

int32_t btts_wait(uint64_t job) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 0);
    if (!j) return -1;
    pthread_mutex_lock(&j->mu);
    while (j->state == BTTS_RUNNING) pthread_cond_wait(&j->cv, &j->mu);
    const int s = j->state;
    pthread_mutex_unlock(&j->mu);
    return s;
}

size_t btts_job_error(uint64_t job, uint8_t * out, size_t cap) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 0);
    if (!j) return put("the job handle is not open", out, cap);
    pthread_mutex_lock(&j->mu);
    const size_t n = put(j->error, out, cap);
    pthread_mutex_unlock(&j->mu);
    return n;
}

#define JOB_FIELD(name, type, expr, bad)                 \
    type name(uint64_t job) {                            \
        Job * j = (Job *) handle_get(KIND_JOB, job, 0);  \
        if (!j) return bad;                              \
        pthread_mutex_lock(&j->mu);                      \
        const type r = (type) (expr);                    \
        pthread_mutex_unlock(&j->mu);                    \
        return r;                                        \
    }
JOB_FIELD(btts_samples, int64_t, j->n, -1)
JOB_FIELD(btts_cut_short, int32_t, j->cut_short, -1)
JOB_FIELD(btts_first_audio_ms, double, j->first_ms, -1)
JOB_FIELD(btts_total_ms, double, j->total_ms, -1)
JOB_FIELD(btts_word_count, int32_t, j->state == BTTS_RUNNING ? 0 : j->n_words, -1)

int64_t btts_word(uint64_t job, int32_t index, uint8_t * text, size_t cap, double * start_s, double * end_s,
                  uint64_t * src_begin, uint64_t * src_end) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 0);
    if (!j) return -1;
    int64_t n = -1;
    pthread_mutex_lock(&j->mu);
    if (j->state != BTTS_RUNNING && index >= 0 && index < j->n_words) {
        const Word * w = &j->words[index];
        n = (int64_t) put(w->text, text, cap);
        if (start_s) *start_s = w->start_s;
        if (end_s) *end_s = w->end_s;
        if (src_begin) *src_begin = (uint64_t) w->src_begin;
        if (src_end) *src_end = (uint64_t) w->src_end;
    }
    pthread_mutex_unlock(&j->mu);
    return n;
}

void btts_free(uint64_t job) {
    Job * j = (Job *) handle_get(KIND_JOB, job, 1);
    if (!j) return;
    atomic_store(&j->cancel, 1);
    pthread_join(j->thread, NULL);
    for (int i = 0; i < j->n_words; i++) free(j->words[i].text);
    free(j->words);
    free(j->pcm);
    free(j->text);
    voice_unref(j->voice);
    model_unref(j->model);
    pthread_cond_destroy(&j->cv);
    pthread_mutex_destroy(&j->mu);
    free(j);
}
