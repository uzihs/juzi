## 8.05.2026

- In the debug version I heard glitches. Is the volume too loud?
- Too little tests as for an LLM-based project, that's my opinion :)
- Don't use `new` at all: use `std::make_unique<>` and `std::make_shared<>`
- Use `auto` when possible
- Release phase of ADSR doesn't smooth the sound out
- The synth often glitches
- Volume control should be in dB
- Pressing 2 keys at once makes the waveform visualization go crazy
- I can easily clip the sound by pressing a key multiple times with a long release
- When I press two keys simultaneously, I get glitches
