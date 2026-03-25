# Domain Reference: Audio Plugins

Load this reference when the user is building an audio plugin (effect, instrument, utility, MIDI tool, or any software that processes or generates audio within a DAW or standalone context).

## Why Audio Plugins Need Special Handling

Audio plugin development involves a technology decision that most other project types don't: there are two fundamentally different layers of choice that beginners won't know to distinguish, and even experienced developers may not have considered both.

If you skip this structure, you'll default to whatever framework is most prominent in your training data. That creates bias — and in a community as diverse as audio development, bias means missed options.

## Audio Plugin Interview Specifics

Follow the standard skill workflow (Step 2) with these domain-specific questions. **Cover all product questions first — what the plugin does, its parameters, and its UI — before moving to the technology decision.** The framework or SDK choice happens last, once you know exactly what you're building.

### What Type of Plugin?
- **Effect** — Takes audio in, modifies it (delay, reverb, distortion, EQ, compressor, etc.)
- **Instrument / Synth** — Generates audio from MIDI or other input
- **Utility** — Measures, routes, or manages audio (meters, tuners, routing tools)
- **MIDI effect** — Processes or generates MIDI data

### For Effects: What Category?
Help narrow scope. Common categories: time-based (delay, reverb), dynamics (compressor, limiter, gate), frequency (EQ, filter), distortion/saturation, modulation (chorus, flanger, phaser), spatial (panning, stereo width).

### Parameters to Nail Down

For each user-facing control, identify:
- Name
- Range (min–max)
- Default value
- Unit (ms, Hz, dB, %, etc.)
- Any safety constraints (e.g., "feedback must never reach 100%")

**Collect all parameters first, then suggest defaults in bulk.** Once you have a complete list of parameters, propose a table with suggested defaults based on domain best practices (e.g., delay time default 500ms, feedback 30%, mix 50%). Ask: *"Here are my suggested defaults — adjust anything that looks off."* Do **not** ask for each parameter's default one at a time. Confirm the full table in a single exchange, then move on.

### Plugin Format and Platform
- Which format(s)? (VST3, AU, CLAP, AAX, standalone, etc.)
- Which OS(es)? (macOS, Windows, Linux)
- Note: if they chose a framework in Layer 1, the framework likely handles multi-format output. If they chose a core SDK, they're targeting a single format.

### UI Expectations
- Default framework UI (fastest path, fine for V1)
- Custom graphics (significant additional scope — flag this)
- Headless / no UI (some utility plugins)

## The Two-Layer Technology Decision

Ask this **after** you've established what the plugin does, its parameters, and its UI expectations. Knowing *what* you're building makes the framework decision more informed — a DSP-heavy plugin, a UI-rich instrument, and a headless utility all have different trade-offs.

Present this as a sequential decision, not a single pick-list.

### Layer 1: Framework or Direct SDK?

This is the fork in the road. Ask it before asking about specific tools.

**For beginners, frame it like this:**
> "There are two ways to build a plugin. You can use a **framework** — that's like a pre-built chassis for a car. It handles the boring stuff (talking to the DAW, building the UI, wrapping your code so it works in different formats) so you can focus on the audio. Or you can go **direct with a core SDK** — that's building from raw metal. More control, more work, deeper understanding of how everything fits together."

**For experienced users:**
> "Are you working with a framework, or going direct against a core SDK?"

**Trade-offs to present:**

| Approach | Pros | Cons |
|---|---|---|
| Framework | Faster development, cross-format support, UI tools included, larger community/docs | Abstraction hides details, framework decisions constrain you, licensing varies |
| Core SDK | Full control, no abstraction overhead, deepest understanding of the format | More boilerplate, you build everything yourself, single-format per SDK |

Let the user decide before moving to Layer 2.

### Layer 2: Which Framework or Which SDK?

Branch based on their Layer 1 answer.

#### If they chose Framework:

Present the landscape openly. **Do not weight or rank these — present trade-offs and let the user decide.** The audio development ecosystem is diverse and opinionated; this skill should be a map, not a travel agent.

**Major frameworks (not exhaustive — the ecosystem evolves):**

- **JUCE (C++)** — Widely used in commercial audio. Large community, extensive documentation, supports VST3/AU/AAX/standalone. Has its own UI framework. Licensing: free for small projects, paid for commercial use above a revenue threshold.
- **iPlug2 (C++)** — Open-source, cross-platform, supports VST2/VST3/AU/AAX/WAM. Includes a graphics layer (IGraphics) and has a gentler onboarding path than raw JUCE for some use cases. Active community.
- **NIH-plug (Rust)** — Modern, Rust-based. Memory safety by default, growing community, supports VST3/CLAP. Fewer tutorials than C++ frameworks but the Rust ecosystem is strong.
- **FAUST (functional DSP language)** — Domain-specific language for DSP. You describe the audio algorithm, FAUST compiles to C++, Rust, or WebAssembly. Excellent for DSP-centric projects where the algorithm is the focus. Can target multiple plugin formats via architecture files.
- **DPF (DISTRHO Plugin Framework)** — Open-source, lightweight C++ framework. Supports LADSPA, DSSI, LV2, VST2, VST3, CLAP, AU, and JACK standalone. Good for Linux-focused or open-source projects.
- **Cabbage / Csound** — Visual instrument builder on top of the Csound audio language. Lower barrier to entry for sound design focused projects.

**Questions to help them choose:**
- "What programming language are you most comfortable with, or most interested in learning?"
- "Is this for learning, for personal use, or something you plan to distribute commercially?"
- "Are there specific DAWs or platforms you need to support?"
- "Is the audio processing (DSP) or the user interface more important to you right now?"

#### If they chose Core SDK:

**Major core SDKs:**

- **VST3 SDK (Steinberg)** — The most widely supported plugin format. Now MIT-licensed (as of October 2025). C++ based. Supported by virtually every major DAW.
- **Audio Unit SDK (Apple)** — Native to macOS and iOS. Required for Logic Pro and GarageBand. Part of Apple's Core Audio framework.
- **CLAP SDK** — Free, open-source plugin standard (MIT license from day one). Modern C API design. Growing DAW support (Bitwig, Reaper, and others).
- **AAX SDK (Avid)** — Required for Pro Tools. Requires a developer agreement with Avid. C++ based.
- **LV2** — Open-source, primarily used on Linux. Modular design with extensions.

**Questions to help them choose:**
- "Which DAW(s) do you or your users work in? That determines which format you need."
- "Are you building this to learn how plugins work under the hood, or to ship a product?"
- "Do you need cross-platform support, or are you targeting a specific OS?"

### Important: Don't Let This Become a Rabbit Hole

The technology decision is important but it's a **means to an end**. Once the user has made their choice (or said "not sure, recommend something"), move on. The PRD itself should stay focused on *what* the plugin does, not *how* it's built. Technology choices go in the CLAUDE.md.

If the user is genuinely stuck, it's OK to make a recommendation — just state your reasoning transparently: "For a first plugin where you want to focus on learning, [X] gives you the shortest path to hearing your code make sound. Here's why..."

## Common Out of Scope Items for Audio Plugins

When pushing on Out of Scope (Step 3), these are the features that most commonly creep into audio plugin projects. Suggest them if the user hasn't addressed them:

- Tempo sync (for time-based effects)
- Modulation / LFO on parameters
- Preset system / preset browser
- Custom UI graphics beyond framework defaults
- Sidechain input
- Oversampling
- Multi-band processing
- A/B comparison
- Undo/redo for parameter changes
- MIDI learn / parameter mapping
- Multiple output configurations (mono, stereo, surround)

Present 3–4 of the most relevant ones based on their project, not the full list.
