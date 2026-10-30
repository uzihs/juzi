#pragma once

#include <juce_core/juce_core.h>

#include <sys/types.h>

namespace juzi::test
{

// Runs the play_midi tool (Tools/play_midi) as a child process with pipes to its stdin and
// stdout, so a test can wait for its "ready" line, start playback, and stop it with Ctrl+C
// (SIGINT) or SIGKILL. POSIX only: the live MIDI tests run on Linux and macOS.
class PlayMidiProcess
{
public:
    PlayMidiProcess () = default;
    ~PlayMidiProcess ();

    // The binary named by the JUZI_PLAY_MIDI environment variable, or a non-existent File.
    static juce::File findExecutable ();

    // Starts play_midi with these arguments. Returns false (with getError()) if it can't start.
    bool start (const juce::File& executable, const juce::StringArray& arguments);

    // Reads stdout until a line equal to `line` arrives. Returns false on timeout or exit.
    bool waitForLine (const juce::String& line, int timeoutMs);

    // Writes a newline to stdin: with --wait, play_midi starts playing.
    void startPlayback ();

    void interrupt (); // SIGINT, as Ctrl+C sends
    void kill ();      // SIGKILL: no chance to send note offs

    // Waits for the process to end and returns its exit code, or -1 on timeout or a signal.
    int waitForExit (int timeoutMs);

    bool isRunning () const noexcept { return pid > 0; }
    const juce::String& getOutput () const noexcept { return output; }
    const juce::String& getError () const noexcept { return error; }

private:
    void readAvailable (int timeoutMs);
    void closePipes ();

    pid_t pid = -1;
    int stdinFd = -1;
    int stdoutFd = -1;
    juce::String output;
    juce::String error;
    int consumedLines = 0;

    JUCE_DECLARE_NON_COPYABLE (PlayMidiProcess)
    JUCE_DECLARE_NON_MOVEABLE (PlayMidiProcess)
};

} // namespace juzi::test
