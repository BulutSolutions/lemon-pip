# The two models

## ear.tnm: sound to words

"Lemon Pip ear", 12 layers, 4 bits, 5.9 MB, English.

- **License: [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**, together with [Lokutor's terms of use](TERMS.md). You may use, share and adapt it for non-commercial purposes, with credit and under the same license. Commercial use needs a written license from Lokutor.
- **Credit:** Oído model by Lokutor (lokutor.com), CC BY-NC-SA 4.0. Adapted from NVIDIA's `stt_en_conformer_ctc_small` (CC BY 4.0). The full notices are in [OIDO-NOTICE.txt](OIDO-NOTICE.txt) and [LICENSE-WEIGHTS](LICENSE-WEIGHTS).
- **What we changed:** we trained `oido_v2b.tnm` further for 5,500 steps on spoken commands for timers and alarms (since 1.0.3 also several orders in one sentence, the volume, cooking and corrections), with room echo and noise, then exported it again with 4 bits.
- **Data used for that:** Timers and Such v1.0 (CC0), LibriSpeech (CC BY 4.0), the alarm and timer recordings of Meta's STOP dataset (its own license, the recordings are not part of this project), 964 computer voices made with Piper from LibriTTS and VCTK (CC BY 4.0), MUSAN noise and music (CC BY 4.0) and rooms from BUT ReverbDB (CC BY 4.0).

How well it hears: we trained four times, each time leaving out a quarter of the speakers, and tested on the 818 commands of the people left out. With the 4-bit files and the text repair in `src/pip_text.c`, 762 led to the right action, 16 to a wrong one and 40 were not understood (without the repair 741 and 16). The ear of 1.0.1 had 767, 15 and 36, which is about the same; on 243 sentences of the newer kinds, spoken by computer voices it had not heard in training, the new one led to the right action 198 times and the old one 157 times. The file here was trained the same way with all speakers, so these numbers are an estimate for it.

## src/pip_text_model.h and pip_text_model2.h: words to a command

Two small networks (266,350 and 827,822 numbers) made from scratch for this project. The first was trained on about 110,000 sentences made by our own programs. The second also learned about 33,000 everyday sentences written by Google's Gemini, and it starts from ready word meanings (GloVe word vectors by Stanford NLP, public domain). It is asked when the first one finds no command, and it also corrects the first one when it is sure that a different command was meant (see `src/pip_words.c`). GPLv3 like the rest of the source.
