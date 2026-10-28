//! End-to-end checks of the `play_midi` binary that need no MIDI hardware.

use std::process::{Command, Output};

fn play_midi(args: &[&str]) -> Output {
    Command::new(env!("CARGO_BIN_EXE_play_midi"))
        .args(args)
        .output()
        .expect("failed to run play_midi")
}

#[test]
fn help_lists_the_poc_option() {
    let output = play_midi(&["--help"]);

    assert!(output.status.success());
    let stdout = String::from_utf8_lossy(&output.stdout);
    assert!(stdout.contains("--poc"), "{stdout}");
    assert!(stdout.contains("90 BPM"), "{stdout}");
}

#[test]
fn version_matches_the_package() {
    let output = play_midi(&["--version"]);

    assert!(output.status.success());
    let stdout = String::from_utf8_lossy(&output.stdout);
    assert_eq!(
        stdout.trim(),
        format!("play_midi {}", env!("CARGO_PKG_VERSION"))
    );
}

#[test]
fn no_arguments_fails_with_a_hint() {
    let output = play_midi(&[]);

    assert!(!output.status.success());
    assert!(output.stdout.is_empty());
    let stderr = String::from_utf8_lossy(&output.stderr);
    assert!(stderr.contains("Use --poc"), "{stderr}");
}

#[test]
fn unknown_option_is_a_usage_error() {
    let output = play_midi(&["--bogus"]);

    assert_eq!(output.status.code(), Some(2));
    let stderr = String::from_utf8_lossy(&output.stderr);
    assert!(stderr.contains("--bogus"), "{stderr}");
}
