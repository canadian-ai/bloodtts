/*
 * adapter_test.c - the C adapter against whichever engine it is linked with.
 *
 *   adapter_test <models-folder> <data-dir> <voice.mtv> <voice transcript> [<absent-folder>]
 *
 * With the stand-in engine every check runs. With Neuphonic's library the checks that depend on the stand-in's
 * fixed timing are skipped, and the rest (errors, handles, lifetimes, repeat calls, cancel, leaks) still run.
 */
#define _POSIX_C_SOURCE 200809L
#include "bloodtts_adapter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                    \
    do {                                                    \
        checks++;                                           \
        if (!(cond)) {                                      \
            failures++;                                     \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__);                   \
            fprintf(stderr, "\n");                          \
        }                                                   \
    } while (0)
#define B(s) (const uint8_t *) (s), strlen(s)

static char g_backbone[1024], g_decoder[1024];
static const char * g_data, * g_voice, * g_transcript;

static uint64_t open_model(void) { return btts_open(B(g_backbone), B(g_decoder), B(g_data), 2); }

static const char * err(void) {
    static char e[512];
    e[btts_error((uint8_t *) e, sizeof e - 1)] = 0;
    return e;
}

/* Reads a job to its end; returns the samples read and the peak. */
static int64_t drain(uint64_t job, float * peak) {
    static float buf[4096];
    int64_t total = 0, n;
    while ((n = btts_read(job, buf, 4096)) > 0) {
        for (int64_t i = 0; i < n; i++) {
            if (peak && fabsf(buf[i]) > *peak) *peak = fabsf(buf[i]);
        }
        total += n;
    }
    return total;
}

int main(int argc, char ** argv) {
    if (argc < 5) {
        fprintf(stderr, "usage: adapter_test <models-folder> <data-dir> <voice.mtv> <voice transcript>\n");
        return 2;
    }
    snprintf(g_backbone, sizeof g_backbone, "%s/neutts-backbone-q8_0.gguf", argv[1]);
    snprintf(g_decoder, sizeof g_decoder, "%s/neutts-decoder-q8_0.gguf", argv[1]);
    g_data = argv[2];
    g_voice = argv[3];
    g_transcript = argv[4];
    const int stub = btts_engine_is_stub();
    char version[128];
    version[btts_version((uint8_t *) version, sizeof version - 1)] = 0;
    printf("engine: %s (%s)\n", version, stub ? "stand-in" : "Neuphonic's library");

    /* Missing and malformed input: each is refused with a reason, and nothing is left open. */
    CHECK(btts_open(B("/nonexistent/backbone.gguf"), B(g_decoder), B(g_data), 0) == 0, "a missing backbone opened");
    CHECK(strstr(err(), "backbone") != NULL, "the error doesn't name the backbone: %s", err());
    CHECK(btts_open(B(g_backbone), B("/nonexistent/decoder.gguf"), B(g_data), 0) == 0, "a missing decoder opened");
    CHECK(btts_open(B(g_voice), B(g_decoder), B(g_data), 0) == 0, "a file that isn't a model opened as the backbone");
    CHECK(btts_voice_open(12345, B(g_voice), B(g_transcript), B("en")) == 0, "a voice opened on a made-up model handle");
    CHECK(btts_read(99, NULL, 0) == -1 && btts_wait(99) == -1 && btts_word_count(99) == -1, "a made-up job handle was accepted");

    const uint64_t model = open_model();
    CHECK(model != 0, "the model didn't open: %s", err());
    if (!model) return 1;
    CHECK(btts_supports(model, B("en")) && btts_supports(model, B("fr")), "en or fr is not supported");
    CHECK(!btts_supports(model, B("xx")), "language xx is supported?");
    CHECK(btts_voice_open(model, B("/nonexistent/voice.mtv"), B(g_transcript), B("en")) == 0, "a missing voice opened");
    CHECK(btts_voice_open(model, B(g_voice), B(g_transcript), B("xx")) == 0, "a voice opened in language xx");
    const uint64_t voice = btts_voice_open(model, B(g_voice), B(g_transcript), B("en"));
    CHECK(voice != 0, "the voice didn't open: %s", err());
    if (!voice) return 1;
    CHECK(btts_start(model, voice, B(""), B("en"), 1, 0) == 0, "empty text was accepted");

    /* A voice from a recording: what is refused, and why. (tests/e2e.sh makes real ones.) */
    static float clip[24000];
    for (int i = 0; i < 24000; i++) clip[i] = 0.2f * sinf((float) i * 0.05f);
    const char * new_voice = "/nonexistent/new.mtv";
    CHECK(btts_voice_create(12345, B(g_backbone), clip, 24000, 24000, B("Hello."), B("en"), B(new_voice)) == -1, "a voice was made with a made-up model");
    CHECK(btts_voice_create(model, B(g_backbone), clip, 0, 24000, B("Hello."), B("en"), B(new_voice)) == -1 && strstr(err(), "empty"), "an empty recording: %s", err());
    CHECK(btts_voice_create(model, B(g_backbone), clip, 24000, 24000, B(""), B("en"), B(new_voice)) == -1 && strstr(err(), "words"), "no transcript: %s", err());
    CHECK(btts_voice_create(model, B("/nonexistent/encoder.gguf"), clip, 24000, 24000, B("Hello."), B("en"), B(new_voice)) == -1 && *err(), "a missing encoder was accepted");
    CHECK(btts_voice_create(model, B(g_backbone), clip, 24000, 24000, B("Hello."), B("xx"), B(new_voice)) == -1 && *err(), "a voice was made in language xx");
    CHECK(btts_start(model, voice, (const uint8_t *) "a\0b", 3, B("en"), 1, 0) == 0, "text with a zero byte was accepted");
    CHECK(btts_start(voice, model, B("Hello."), B("en"), 1, 0) == 0, "swapped handles were accepted");

    /* One call: audio, words in order, source ranges that point at the words. */
    const char * text = "Every industry has problems worth solving. You know the industry.";
    uint64_t job = btts_start(model, voice, B(text), B("en"), 1, 1);
    CHECK(job != 0, "the job didn't start: %s", err());
    float peak = 0;
    const int64_t got = drain(job, &peak);
    CHECK(btts_wait(job) == BTTS_DONE, "the job ended in state %d", btts_wait(job));
    CHECK(got > 0 && got == btts_samples(job), "read %lld samples, the job has %lld", (long long) got, (long long) btts_samples(job));
    CHECK(peak > 0.01f && peak <= 1.0f, "peak %.3f is silent or clips", peak);
    CHECK(btts_cut_short(job) == 0, "a 4 s text was cut short");
    CHECK(btts_first_audio_ms(job) >= 0 && btts_total_ms(job) >= btts_first_audio_ms(job), "timings are out of order");
    const int n_words = btts_word_count(job);
    CHECK(n_words >= 8, "only %d words", n_words);
    double last_end = 0;
    uint64_t last_src = 0;
    for (int i = 0; i < n_words; i++) {
        char w[64];
        double a = -1, b = -1;
        uint64_t sb = 0, se = 0;
        const int64_t len = btts_word(job, i, (uint8_t *) w, sizeof w - 1, &a, &b, &sb, &se);
        CHECK(len > 0, "word %d has no text", i);
        if (len < 0) break;
        w[len] = 0;
        CHECK(a >= 0 && a < b && b <= (double) got / BTTS_SAMPLE_RATE + 0.02, "word %d (%s) is at %.3f..%.3f", i, w, a, b);
        CHECK(a + 0.25 >= last_end, "word %d (%s) starts before the one before it ends", i, w);
        CHECK(sb <= se && se <= strlen(text) && sb >= last_src, "word %d (%s) has source range %llu..%llu", i, w, (unsigned long long) sb, (unsigned long long) se);
        if (stub) CHECK(se - sb == (uint64_t) len && memcmp(text + sb, w, (size_t) len) == 0, "word %d (%s) doesn't match its source range", i, w);
        last_end = b;
        last_src = sb;
    }
    CHECK(btts_word(job, n_words, NULL, 0, NULL, NULL, NULL, NULL) < 0, "a word past the end was returned");
    btts_free(job);
    CHECK(btts_samples(job) == -1, "a freed job handle still answers");

    /* The same seed gives the same audio; repeated calls on one model don't leak or drift. */
    int64_t first = -1;
    for (int i = 0; i < 20; i++) {
        job = btts_start(model, voice, B(text), B("en"), 7, 0);
        const int64_t n = drain(job, NULL);
        CHECK(btts_wait(job) == BTTS_DONE, "repeat %d ended in state %d", i, btts_wait(job));
        if (first < 0) first = n;
        CHECK(n == first, "repeat %d made %lld samples, the first made %lld", i, (long long) n, (long long) first);
        btts_free(job);
    }

    /* Two jobs on one model queue behind each other; both finish. */
    const uint64_t j1 = btts_start(model, voice, B(text), B("en"), 1, 1);
    const uint64_t j2 = btts_start(model, voice, B("We build the software."), B("en"), 1, 1);
    CHECK(j1 && j2, "two jobs on one model didn't both start");
    CHECK(btts_wait(j2) == BTTS_DONE && btts_wait(j1) == BTTS_DONE, "queued jobs didn't both finish");
    btts_free(j1);
    btts_free(j2);

    /* A bad language fails in the job, with a reason. */
    job = btts_start(model, voice, B("Hello."), B("xx"), 1, 0);
    CHECK(btts_wait(job) == BTTS_FAILED, "language xx ended in state %d", btts_wait(job));
    char why[256];
    why[btts_job_error(job, (uint8_t *) why, sizeof why - 1)] = 0;
    CHECK(strstr(why, "xx") != NULL, "the job's error doesn't name the language: %s", why);
    btts_free(job);

    /* Cancel: the job stops early and says so. (Needs an engine that takes time: BLOODTTS_STUB_RTF for the stand-in.) */
    const char * longer = "One two three four five six seven eight nine ten. One two three four five six seven eight nine ten. "
                          "One two three four five six seven eight nine ten. One two three four five six seven eight nine ten.";
    job = btts_start(model, voice, B(longer), B("en"), 1, 1);
    float one[1920];
    const int64_t before = btts_read(job, one, 1920);
    btts_cancel(job);
    const int state = btts_wait(job);
    CHECK(before > 0, "nothing could be read before the cancel");
    CHECK(state == BTTS_CANCELLED || state == BTTS_DONE, "a cancelled job ended in state %d", state);
    if (getenv("BLOODTTS_STUB_RTF") || !stub) {
        CHECK(state == BTTS_CANCELLED, "cancel didn't stop the job (state %d)", state);
        CHECK(btts_samples(job) < (int64_t) BTTS_SAMPLE_RATE * 20, "cancel left %lld samples", (long long) btts_samples(job));
    }
    btts_free(job);

    /* Lifetimes: closing the voice and the model while a job runs is safe; the job still finishes. */
    job = btts_start(model, voice, B(text), B("en"), 1, 1);
    btts_voice_close(voice);
    btts_close(model);
    CHECK(btts_voice_open(model, B(g_voice), B(g_transcript), B("en")) == 0, "a closed model handle still opens voices");
    CHECK(drain(job, NULL) > 0 && btts_wait(job) == BTTS_DONE, "the job didn't survive closing its model and voice");
    btts_free(job);
    btts_voice_close(voice); /* twice: ignored */
    btts_close(model);
    CHECK(btts_live(1) == 0 && btts_live(2) == 0 && btts_live(3) == 0, "left open: %d models, %d voices, %d jobs", btts_live(1), btts_live(2), btts_live(3));

    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
