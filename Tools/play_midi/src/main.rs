//! `play_midi` - command line MIDI player for exercising the Juzi synth.

mod abc;
mod player;
mod poc;

use clap::Parser;
use std::error::Error;
use std::path::PathBuf;
use std::process::ExitCode;

#[derive(Parser)]
#[command(version, about)]
struct Cli {
    /// Proof of concept: create a virtual MIDI output port and loop C3
    /// (quarter note on, quarter note rest) at 90 BPM until Ctrl+C.
    #[arg(long, conflicts_with_all = ["file", "notes"])]
    poc: bool,

    /// ABC file to play (see ABC.md), or `-` for stdin.
    file: Option<PathBuf>,

    /// ABC notes to play, given inline, e.g. -n "[K:G][L:1/4] GABc | d2B2".
    #[arg(short, long, conflicts_with = "file")]
    notes: Option<String>,

    /// Play the tune with this reference number (`X:`) instead of the first one.
    #[arg(short, long)]
    tune: Option<u32>,

    /// Repeat the sequence until Ctrl+C.
    #[arg(short, long = "loop")]
    looping: bool,

    /// Parse and print the events without opening a MIDI port.
    #[arg(long)]
    dry_run: bool,
}

fn main() -> ExitCode {
    let cli = Cli::parse();
    match run(&cli) {
        Ok(()) => ExitCode::SUCCESS,
        Err(err) => {
            eprintln!("error: {err}");
            ExitCode::FAILURE
        }
    }
}

fn run(cli: &Cli) -> Result<(), Box<dyn Error>> {
    if cli.poc {
        return poc::run();
    }

    let (source, text) = match (&cli.notes, &cli.file) {
        (Some(notes), _) => ("--notes".to_owned(), notes.clone()),
        (None, Some(path)) if path.as_os_str() == "-" => (
            "<stdin>".to_owned(),
            std::io::read_to_string(std::io::stdin())?,
        ),
        (None, Some(path)) => (
            path.display().to_string(),
            std::fs::read_to_string(path).map_err(|err| format!("{}: {err}", path.display()))?,
        ),
        (None, None) => {
            return Err(
                "nothing to play: pass a file, --notes \"...\", or --poc (see --help)".into(),
            )
        }
    };

    let sequence = abc::parse(&text, cli.tune).map_err(|err| format!("{source}:{err}"))?;
    if cli.dry_run {
        player::print(&sequence);
        Ok(())
    } else {
        player::run(&sequence, cli.looping)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use clap::CommandFactory;

    #[test]
    fn cli_definition_is_valid() {
        Cli::command().debug_assert();
    }

    #[test]
    fn poc_flag_is_off_by_default() {
        assert!(!Cli::try_parse_from(["play_midi"]).unwrap().poc);
        assert!(Cli::try_parse_from(["play_midi", "--poc"]).unwrap().poc);
    }

    #[test]
    fn unknown_arguments_are_rejected() {
        assert!(Cli::try_parse_from(["play_midi", "--bogus"]).is_err());
        assert!(Cli::try_parse_from(["play_midi", "--poc=yes"]).is_err());
    }

    #[test]
    fn poc_cannot_be_combined_with_a_tune() {
        assert!(Cli::try_parse_from(["play_midi", "--poc", "tune.abc"]).is_err());
        assert!(Cli::try_parse_from(["play_midi", "--poc", "-n", "CDE"]).is_err());
        assert!(Cli::try_parse_from(["play_midi", "tune.abc", "-n", "CDE"]).is_err());
    }

    #[test]
    fn tune_options_parse() {
        let cli = Cli::try_parse_from([
            "play_midi",
            "tunes.abc",
            "--tune",
            "3",
            "--loop",
            "--dry-run",
        ])
        .unwrap();
        assert_eq!(cli.tune, Some(3));
        assert!(cli.looping && cli.dry_run);
    }
}
