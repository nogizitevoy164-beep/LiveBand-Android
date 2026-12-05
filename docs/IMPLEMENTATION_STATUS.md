# Automatic accompaniment implementation status

## Decisions

`TZ_LiveBand.md` was not present in the upstream checkout or the supplied attachment.
The pasted implementation brief is therefore the governing specification; older project
documents are used only where they do not conflict. The existing afrobeats MIDI patterns
are reused for the Ballad/Pop/Rock metadata variants so the package does not add a new
sample dependency.

## Milestones

- 0: the existing audio core, latency probe, file-input mode and ASIO/WASAPI support were
  retained. Automatic device selection now tries ASIO, WASAPI Exclusive and WASAPI Low
  Latency, with 64/128/256-sample buffer candidates.
- 1: the existing YIN/level/onset analyzer is connected to a calibrated voice activity
  detector with attack hysteresis and a 3.5-second silence release.
- 2: the existing Krumhansl-style estimator remains the key source; locked-key modulation
  is now allowed only after a strong shadow key persists for 1.5 seconds and at least six
  seconds have elapsed since the previous modulation.
- 3: `TempoEstimator` uses rolling vocal onsets, autocorrelation-style interval scoring,
  confidence, lock hysteresis and slow tempo following. Automatic starts use the style's
  soft staged entry and adjust tempo only after confidence is high.
- 4: `ChordEngine` chooses a diatonic triad once per bar from sung pitch-class energy,
  with root/transition/inertia weighting and a deterministic HMM upgrade path.
- 5: `StyleSelector` classifies Ballad/Pop/Rock from tempo and energy; the default UI is a
  Russian minimal surface with a large state, note/key/chord/BPM display, master volume,
  and a hidden Advanced panel for manual controls.
- 6: automatic fade-in/fade-out is implemented through the audio engine's master band gain;
  the existing session recorder, RT allocation guard, xrun/callback counters and latency
  tester remain available for soak testing.
- 7: `tools/package_windows.ps1` produces a portable folder and ZIP containing
  `LiveBand.exe`, assets and licence notices. CPack also emits ZIP/NSIS metadata on Windows.

## Verification

The prescribed build could not run in this environment: the system initially had only
Python 3.12 on `PATH`; a user-local CMake/Ninja install was attempted successfully, but
the required MSVC `cl.exe` compiler is not installed. CMake configuration therefore stops
before compiling. No hardware loopback is available, so no RTL number is claimed here.
`ctest --preset windows-release` consequently reports that no tests were found because
there is no configured test tree.
On a Windows 10/11 PC with VS 2022, run:

```text
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
powershell -ExecutionPolicy Bypass -File tools/package_windows.ps1
```

For the in-app RTL check, connect an output to an input (or hold a headset microphone on
its ear cup), run “Measure latency” in Advanced, take the median of seven chirps, and keep
the reported driver/sample-rate/buffer tuple with the result. For a live acceptance check,
sing rhythmic syllables for 8 seconds, verify key lock by about 6 seconds, confirm drums
enter only after tempo confidence, then stop singing and verify fade-out after about 3.5
seconds of silence. Run the file-input mode for a 30-minute unattended soak and confirm
zero callback overruns, dropped frames and audio discontinuities.
