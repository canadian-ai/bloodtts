/*
 * bloodtts_adapter.h - a small C layer between Blood and Neuphonic's neutts.h.
 *
 * Why it exists: neutts.h hands audio and words to callbacks and returns pointers the caller must free in the right
 * order. This layer turns that into plain calls with numbers and buffers, so the Blood side holds no C pointer and
 * registers no callback:
 *
 *   - Models, voices and jobs are 64-bit handles. A stale or wrong handle is refused, never dereferenced.
 *   - A job speaks on its own thread. The caller pulls samples with btts_read, which waits for the next piece.
 *   - A model takes one call at a time (upstream's rule): jobs on one model queue behind each other.
 *   - A job keeps its model and voice alive. Closing either while a job runs is safe; they go when the job goes.
 *   - btts_cancel stops a job at its next piece of audio.
 *
 * Text arguments are UTF-8 bytes with a length (no terminating zero needed). Functions that can fail return 0 (for a
 * handle) or a negative number; btts_error then says why, for the calling thread.
 *
 * This file is BloodTTS's own (MIT). It includes upstream's neutts.h unmodified and links libneutts.
 */
#ifndef BLOODTTS_ADAPTER_H
#define BLOODTTS_ADAPTER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BTTS_SAMPLE_RATE 24000

/* Job states, as btts_wait and btts_state return them. */
#define BTTS_RUNNING   0
#define BTTS_DONE      1
#define BTTS_FAILED    2
#define BTTS_CANCELLED 3

/* The engine's version text and whether it is the stand-in (1) or Neuphonic's library (0). */
size_t  btts_version(uint8_t * out, size_t cap);
int32_t btts_engine_is_stub(void);
/* Why the last call on this thread failed. Returns the length written. */
size_t  btts_error(uint8_t * out, size_t cap);

/* threads <= 0: the engine's default. data_dir: the folder the upstream build makes (neutts-data). */
uint64_t btts_open(const uint8_t * backbone, size_t backbone_len, const uint8_t * decoder, size_t decoder_len,
                   const uint8_t * data_dir, size_t data_dir_len, int32_t threads);
void     btts_close(uint64_t model);
int32_t  btts_supports(uint64_t model, const uint8_t * lang, size_t lang_len);

uint64_t btts_voice_open(uint64_t model, const uint8_t * path, size_t path_len, const uint8_t * transcript,
                         size_t transcript_len, const uint8_t * lang, size_t lang_len);
void     btts_voice_close(uint64_t voice);

/* Makes a voice from a recording and writes it to `out_path` as a .mtv file, to open with the same transcript and
   language. encoder: neutts-voice-encoder-q8_0.gguf, read for this call only. samples: mono, -1..1, at `rate` Hz (8000 to
   192000), up to 20 s; 5 to 8 s is best. transcript: every word that is said. Returns the BTTS_VOICE_* bits that apply (0:
   nothing to say about it), or -1. Only for a voice you have the right to use. */
#define BTTS_VOICE_SHORT      1   /* under 3 s of speech: less like them */
#define BTTS_VOICE_LONG       2   /* over 15 s: every request is slower */
#define BTTS_VOICE_EDGE_NOISE 4   /* maybe a sound before the first word or after the last */
#define BTTS_VOICE_TIMING     8   /* some of the voice's word times may be off */
#define BTTS_VOICE_TRANSCRIPT 16  /* the transcript doesn't seem to be what is said */
#define BTTS_VOICE_NOISY      32
#define BTTS_VOICE_PHONE      64  /* the quality of a phone call */
#define BTTS_VOICE_ECHO       128
int32_t  btts_voice_create(uint64_t model, const uint8_t * encoder, size_t encoder_len, const float * samples,
                           size_t n_samples, int32_t rate, const uint8_t * transcript, size_t transcript_len,
                           const uint8_t * lang, size_t lang_len, const uint8_t * out_path, size_t out_path_len);

/* Starts speaking on a new thread. sentences 1: one sentence at a time (upstream's sentence mode). */
uint64_t btts_start(uint64_t model, uint64_t voice, const uint8_t * text, size_t text_len, const uint8_t * lang,
                    size_t lang_len, uint64_t seed, int32_t sentences);
/* The next samples (24 kHz mono, -1..1): waits until some are ready. > 0: how many were written. 0: the job has
   ended and everything was read. < 0: a bad handle. Check btts_wait for how it ended. */
int64_t  btts_read(uint64_t job, float * out, size_t cap);
void     btts_cancel(uint64_t job);
/* Waits for the job to end and returns BTTS_DONE, BTTS_FAILED or BTTS_CANCELLED (< 0: a bad handle). */
int32_t  btts_wait(uint64_t job);
int32_t  btts_state(uint64_t job);
/* After the job has ended. */
size_t   btts_job_error(uint64_t job, uint8_t * out, size_t cap);
int64_t  btts_samples(uint64_t job);
int32_t  btts_cut_short(uint64_t job);
double   btts_first_audio_ms(uint64_t job);
double   btts_total_ms(uint64_t job);
int32_t  btts_word_count(uint64_t job);
/* Word `index`: its text into `text` (returns the length, < 0 on a bad index), times in seconds, and its byte range
   in the text the job was given. */
int64_t  btts_word(uint64_t job, int32_t index, uint8_t * text, size_t cap, double * start_s, double * end_s,
                   uint64_t * src_begin, uint64_t * src_end);
/* Cancels if still running, waits, and frees the job. */
void     btts_free(uint64_t job);

/* Makes a closed pipe an error the program can report (a failed write), not a signal that kills it. */
void     btts_quiet_pipes(void);

/* Whether standard input has something to read right now. A closed pipe with nothing left in it does not. */
int32_t  btts_input_waiting(void);

/* The most memory this process has held, in kilobytes (0 if the system doesn't say). */
int64_t  btts_peak_rss_kb(void);

/* How many models, voices and jobs are open: for leak tests. */
int32_t  btts_live(int32_t kind);

#ifdef __cplusplus
}
#endif
#endif
