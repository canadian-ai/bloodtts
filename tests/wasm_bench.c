/* wasm_bench.c - speed of the engine in WASM, under Node. One warm-up and three timed runs.
 *   wasm_bench <models> <data> <voice.mtv> <voice transcript> <lang> <threads> <text> [<out.f32> [<runs>]] */
#include "bloodtts_adapter.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define B(s) (const uint8_t *) (s), strlen(s)
int main(int argc, char ** a) {
    char bb[512], dd[512], e[512] = {0}; static float buf[4096];
    if (argc < 8) return 2;
    snprintf(bb, 512, "%s/neutts-backbone-q8_0.gguf", a[1]); snprintf(dd, 512, "%s/neutts-decoder-q8_0.gguf", a[1]);
    uint64_t m = btts_open(B(bb), B(dd), B(a[2]), atoi(a[6]));
    uint64_t v = m ? btts_voice_open(m, B(a[3]), B(a[4]), B(a[5])) : 0;
    if (!v) { btts_error((uint8_t *) e, 511); printf("no voice: %s\n", e); return 1; }
    for (int r = 0; r < (argc > 9 ? atoi(a[9]) : 4); r++) {
        uint64_t j = btts_start(m, v, B(a[7]), B(a[5]), 1, 0); int64_t n;
        FILE * f = r == 0 && argc > 8 ? fopen(a[8], "wb") : NULL;
        while ((n = btts_read(j, buf, 4096)) > 0) if (f) fwrite(buf, 4, (size_t) n, f);
        if (f) fclose(f);
        int st = btts_wait(j); double s = (double) btts_samples(j) / 24000.0;
        printf("threads %s run %d state %d: %.2f s of audio in %.0f ms, RTF %.3f, first audio %.0f ms, %d words\n", a[6], r, st, s, btts_total_ms(j), btts_total_ms(j) / 1000.0 / s, btts_first_audio_ms(j), btts_word_count(j));
        btts_free(j);
    }
    return 0;
}
