#include "PlayMidiProcess.h"

#include <algorithm>
#include <array>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <string>
#include <unistd.h>
#include <vector>

extern char** environ; // NOLINT(readability-redundant-declaration): not declared by every libc

namespace juzi::test
{

PlayMidiProcess::~PlayMidiProcess ()
{
    if (isRunning ())
    {
        kill ();
        waitForExit (2000);
    }
    closePipes ();
}

juce::File PlayMidiProcess::findExecutable ()
{
    const auto path = juce::SystemStats::getEnvironmentVariable ("JUZI_PLAY_MIDI", {});
    if (path.isEmpty () || !juce::File::isAbsolutePath (path))
        return {};
    return juce::File (path);
}

bool PlayMidiProcess::start (const juce::File& executable, const juce::StringArray& arguments)
{
    // A write to the stdin of a process that has already exited must fail, not kill the test.
    std::signal (SIGPIPE, SIG_IGN);

    std::array<int, 2> toChild{-1, -1};
    std::array<int, 2> fromChild{-1, -1};
    if (pipe (toChild.data ()) != 0 || pipe (fromChild.data ()) != 0)
    {
        error = "pipe() failed";
        return false;
    }

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init (&actions);
    posix_spawn_file_actions_adddup2 (&actions, toChild[0], STDIN_FILENO);
    posix_spawn_file_actions_adddup2 (&actions, fromChild[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2 (&actions, fromChild[1], STDERR_FILENO);
    for (const int fd : {toChild[0], toChild[1], fromChild[0], fromChild[1]})
        posix_spawn_file_actions_addclose (&actions, fd);

    std::vector<std::string> storage;
    storage.push_back (executable.getFullPathName ().toStdString ());
    for (const auto& argument : arguments)
        storage.push_back (argument.toStdString ());
    std::vector<char*> argv;
    for (auto& s : storage)
        argv.push_back (s.data ());
    argv.push_back (nullptr);

    const int result = posix_spawn (&pid, storage.front ().c_str (), &actions, nullptr, argv.data (), environ);
    posix_spawn_file_actions_destroy (&actions);
    close (toChild[0]);
    close (fromChild[1]);
    stdinFd = toChild[1];
    stdoutFd = fromChild[0];

    if (result != 0)
    {
        pid = -1;
        error = "posix_spawn failed: " + juce::String (std::strerror (result));
        closePipes ();
        return false;
    }

    fcntl (stdoutFd, F_SETFL, fcntl (stdoutFd, F_GETFL) | O_NONBLOCK);
    return true;
}

void PlayMidiProcess::readAvailable (int timeoutMs)
{
    if (stdoutFd < 0)
        return;

    pollfd descriptor{stdoutFd, POLLIN, 0};
    if (poll (&descriptor, 1, timeoutMs) <= 0)
        return;

    std::array<char, 4096> buffer{};
    for (;;)
    {
        const auto count = read (stdoutFd, buffer.data (), buffer.size ());
        if (count <= 0)
        {
            if (count == 0)
                closePipes (); // end of output: the process has exited
            return;
        }
        output += juce::String::fromUTF8 (buffer.data (), static_cast<int> (count));
    }
}

bool PlayMidiProcess::waitForLine (const juce::String& line, int timeoutMs)
{
    const auto deadline = juce::Time::getMillisecondCounterHiRes () + timeoutMs;
    for (;;)
    {
        juce::StringArray lines;
        lines.addLines (output);
        // The last element may be a partial line still being written.
        const int complete = output.endsWithChar ('\n') ? lines.size () : lines.size () - 1;
        for (int i = consumedLines; i < complete; ++i)
        {
            if (lines[i].trim () == line)
            {
                consumedLines = i + 1;
                return true;
            }
        }

        const auto remaining = deadline - juce::Time::getMillisecondCounterHiRes ();
        if (remaining <= 0 || stdoutFd < 0)
            return false;
        readAvailable (static_cast<int> (std::min (remaining, 50.0)));
    }
}

void PlayMidiProcess::startPlayback ()
{
    if (stdinFd >= 0)
    {
        [[maybe_unused]] const auto written = write (stdinFd, "\n", 1);
    }
}

void PlayMidiProcess::interrupt ()
{
    if (isRunning ())
        ::kill (pid, SIGINT);
}

void PlayMidiProcess::kill ()
{
    if (isRunning ())
        ::kill (pid, SIGKILL);
}

int PlayMidiProcess::waitForExit (int timeoutMs)
{
    if (!isRunning ())
        return -1;

    const auto deadline = juce::Time::getMillisecondCounterHiRes () + timeoutMs;
    for (;;)
    {
        readAvailable (0);
        int status = 0;
        const auto finished = waitpid (pid, &status, WNOHANG);
        if (finished == pid)
        {
            pid = -1;
            for (int i = 0; i < 10 && stdoutFd >= 0; ++i)
                readAvailable (10);
            return WIFEXITED (status) ? WEXITSTATUS (status) : -1;
        }
        if (juce::Time::getMillisecondCounterHiRes () > deadline)
            return -1;
        juce::Thread::sleep (10);
    }
}

void PlayMidiProcess::closePipes ()
{
    for (int* fd : {&stdinFd, &stdoutFd})
    {
        if (*fd >= 0)
        {
            close (*fd);
            *fd = -1;
        }
    }
}

} // namespace juzi::test
