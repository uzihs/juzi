//! `play_midi` - command line MIDI player for exercising the Juzi synth.

mod poc;

use clap::Parser;
use std::process::ExitCode;

#[derive(Parser)]
#[command(version, about)]
struct Cli {
    /// Proof of concept: create a virtual MIDI output port and loop C3
    /// (quarter note on, quarter note rest) at 90 BPM until Ctrl+C.
    #[arg(long)]
    poc: bool,
}

fn main() -> ExitCode {
    let cli = Cli::parse();

    if !cli.poc {
        eprintln!("Nothing to do. Use --poc to run the proof of concept (see --help).");
        return ExitCode::FAILURE;
    }

    match poc::run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(err) => {
            eprintln!("error: {err}");
            ExitCode::FAILURE
        }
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
}
