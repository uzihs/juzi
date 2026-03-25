# Example: Simple Digital Delay Plugin

This example shows a single-feature PRD for an audio plugin. The user came in with moderate detail ("I want to build a delay plugin") so the interview moved quickly — mostly confirming specifics and pushing on Out of Scope.

---

## The Interview (summarized)

1. "New project or existing?" → New, from scratch
2. "What parameters does the delay need?" → Time, feedback, mix
3. "Let's get specific — delay time range?" → 1–2000ms, default 500ms
4. "Feedback range?" → 0–95%, cap in DSP not just the UI
5. "Stereo processing?" → Yes, same settings both channels
6. "Do you want to use a framework that handles the plumbing, or build directly against a core SDK?" → Framework
7. "Do you have a framework in mind, or want to talk through what's available?" → User chose their preferred framework
7. "What's out of scope?" → No tempo sync, no modulation, no presets

---

## The PRD

```markdown
# PRD: Simple Digital Delay Plugin

## Goal
Build a clean digital delay effect that sounds good out of the box. A musician should be able to load it, turn a few knobs, and get usable delay on any source.

## Features
| Parameter    | Range         | Default | Notes                              |
|-------------|---------------|---------|-------------------------------------|
| Delay Time  | 1–2000 ms     | 500 ms  | Smoothed to avoid clicks            |
| Feedback    | 0–95%         | 30%     | Cap below 100% to prevent runaway   |
| Mix         | 0–100%        | 50%     | Dry/wet blend                       |

## Behaviour
- Stereo in, stereo out (process L and R independently with same settings)
- Delay line uses circular buffer
- On bypass, pass audio through untouched
- Feedback must never exceed 95% — safety cap in the DSP, not just the UI

## Out of Scope
- Tempo sync
- Modulation / chorus effects
- Ping-pong or multi-tap
- Preset system
- Custom UI graphics (default framework look-and-feel is fine for V1)
```

## Why This Works

This PRD is 20 lines. Every parameter has an exact range, default, and implementation note. The Out of Scope section prevents the five most common ways Claude would over-build this: tempo sync, modulation, multi-tap, presets, and custom graphics. Without those boundaries, a "simple delay" prompt reliably produces 2000+ lines of code instead of 200.

---

## Good vs. Bad: Side by Side

### Features section

**Bad — vague, no specifics:**
```
- Adjustable delay time
- Feedback control with limiting
- Wet/dry mix knob
```
Claude sees "adjustable delay time" and picks an arbitrary range. Maybe 0–5000ms, maybe 10–1000ms. You get whatever it guesses.

**Good — exact constraints:**
```
| Parameter    | Range         | Default | Notes                              |
|-------------|---------------|---------|-------------------------------------|
| Delay Time  | 1–2000 ms     | 500 ms  | Smoothed to avoid clicks            |
| Feedback    | 0–95%         | 30%     | Cap below 100% to prevent runaway   |
```
Claude knows exactly what to build. No guessing, no surprises.

### Out of Scope section

**Bad — generic:**
```
- Additional features will be considered for future releases
```
This tells Claude nothing. It'll still add tempo sync and a preset system.

**Good — specific deferrals:**
```
- Tempo sync
- Modulation / chorus effects
- Ping-pong or multi-tap
- Preset system
- Custom UI graphics (default framework look-and-feel is fine for V1)
```
Each item is a specific feature Claude now knows NOT to build.
