# BloodTTS beside Kokoro

`raw.jsonl` is what `benchmarks/compare_kokoro.py` printed, one line per process; `table.md` is the same as a table.
AMD Ryzen 7 4800H laptop, 4 threads, no GPU, 2026-12-30. kokoro-onnx 0.7.0, onnxruntime 1.32.0, the model files Pipecat 1.19.0 downloads
(`kokoro-v1.0.onnx`, 325.5 MB, and its 8-bit version, 92.4 MB). BloodTTS: 21 requests a row. Kokoro: 12.

BloodTTS was run before and after the English Kokoro rows, to see whether the laptop slowed down in between. It had not: 0.166 and 0.169.
An earlier round, straight after a long 3D render, was slower for BloodTTS (0.187) and about the same for Kokoro in English (0.64). It is not used.
