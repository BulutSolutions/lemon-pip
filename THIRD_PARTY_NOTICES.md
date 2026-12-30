# Third-party notices

The program is licensed under the GNU GPL v3 (see [LICENSE](LICENSE)). The parts below keep their own licenses.

| Part | Where | License |
| --- | --- | --- |
| Speech engine `tinyasr` by Lokutor (Hashing Works, S.L.L.), [oido](https://github.com/lokutor-ai/oido) commit c8d6032, changed by us in December 2026: speech pieces while other people talk (`tasr_seg`), how sure the ear is and where its memory lies (`tasr_nemo`), weight loading (`kernels.c`) | `lib/tinyasr` | GPL v3 |
| Speech model, based on Oído and NVIDIA's `stt_en_conformer_ctc_small` | `models/ear.tnm` | CC BY-NC-SA 4.0 and Lokutor's terms, see [models](models/README.md) |
| ES7210 and ES8311 drivers by Espressif | `lib/es7210`, `lib/es8311` | [Apache 2.0](licenses/esp-idf-apache.txt) |
| ESP-IDF 5.5 libraries (from arduino-esp32 3.3.5), linked into the firmware | downloaded by the build | [Apache 2.0](licenses/esp-idf-apache.txt), with [FreeRTOS](licenses/freertos.txt), [newlib](licenses/newlib.txt), [Xtensa files](licenses/xtensa.txt), [TLSF](licenses/tlsf.txt), [FatFs](licenses/fatfs.txt) |
| Fredoka typeface | `tools/fonts`, drawn into `src/pip_assets.h` | [SIL Open Font License 1.1](licenses/font-fredoka.txt) |
| Spoken answers made with Kokoro-82M (voice af_heart) | `assets/voice.bin` | Kokoro is Apache 2.0 |
| The lemon's hands start from "Hand - Stylized", Blender Studio Human Base Meshes | pictures in `assets/lemon.bin` | CC0 |

The lemon character, its pictures and the four bell sounds were made for this project.

## GloVe word vectors

The second text model starts from the GloVe word vectors `glove-wiki-gigaword-100` by Jeffrey Pennington, Richard Socher and Christopher D. Manning (Stanford NLP). They are in the public domain (Open Data Commons Public Domain Dedication and License 1.0). Only the parts needed for about 9,000 words are inside the model. https://nlp.stanford.edu/projects/glove/
