# Rebirth1000

Rebirth1000 is a standalone pattern sequencer and song arranger. Build a groove in **Rack**, record a performance into **Arrange**, then open a clip in the **MIDI Editor** to change individual notes or drum hits. The Rack and song share the instruments, mixer, effects, and transport.

## Download for Windows

**[Download the Windows x64 installer from the latest release](https://github.com/w33nie/Rebirth1000-DAW/releases/latest).** Under **Assets**, choose the file ending in `-win64-Setup.exe`. Run it, choose a per-user or system-wide installation, then open **Rebirth1000** from the Start menu. The installer includes all seven instruments, factory disks, presets, the spring impulse response, and the required Visual C++ runtime.

The matching `.sha256` file contains the installer checksum. To verify a download, run `Get-FileHash .\Rebirth1000-*-win64-Setup.exe -Algorithm SHA256` in PowerShell from the download folder and compare the hash. Earlier versions and other platform downloads are on the [Releases page](https://github.com/w33nie/Rebirth1000-DAW/releases).

![Rebirth1000 Rack on Windows showing the 808 step sequencer, per-voice FL, DLY and RVB controls, mixer strip, and the FLANGER, DELAY and SPRING send panels](docs/images/rebirth1000-rack.png)

## First session

1. Choose an audio output under **Options**. Use **New > Empty Rack** to start with empty patterns. Select **Rack** and use **+ INSTRUMENT** to add another machine.
2. On the **808**, choose BD and activate steps 1, 5, 9, and 13. Select CH to add a hi-hat part. On the **303**, click pitches in the grid and add accents or slides below.
3. Turn **Song Mode** off and press **Space** to hear the selected patterns. Each instrument has its own pattern selection. Change the tempo in the top transport.
4. Use **REC** to capture a Rack performance into song clips. Switch to **Arrange** with **Tab**, enable **Song Mode**, and play the arrangement. Double-click a clip to edit it.
5. Use **Save** to keep the project. **Export** in Arrange renders the song to WAV or FLAC.

## Instruments

| Instrument | Sound and Rack controls |
| --- | --- |
| **303** | Monophonic bass line with saw or square wave, resonant filter, envelope modulation, accents, and slides. |
| **101** | Monophonic synthesizer with oscillator and sub-oscillator mixing, filter, envelope, LFO, and portamento. The pitch grid programs the line one step at a time. |
| **808** | Drum machine with individual voice controls, tom/conga and other paired sounds, accents, and per-voice step editing. |
| **909** | Drum machine combining synthesized percussion with sampled sounds. Select a voice to program its hits, mute it in the pattern, or edit its send settings. |
| **950** | Polyphonic sampler that reads S900/S950 HFE disks and their programs. The Rack has a velocity lane. With the bundled drum disk, the editor labels the mapped piano keys with drum names. |
| **106** | Polyphonic Juno-style synthesizer with a 128-patch factory bank, SysEx patch or bank loading, chorus, and patch morphing. |
| **dx7** | Six-operator FM synthesizer with factory cartridges, SysEx cartridge loading, polyphonic sequencing, and patch selection. |

## Rack

Each instrument has four banks of eight patterns. Select a bank and number, set **STEPS**, then enter notes or hits. Click a melodic instrument's **STEP SEQUENCER** strip to fold or unfold its grid. On drums, a drag starting on an empty step paints hits on; starting on an active step paints them off. Voice mutes belong to the selected drum pattern. The mixer strip controls the whole instrument's level, pan, sends, mute, solo, and effect routing.

**Pattern chains.** Click **Edit** beside **Chain**, then click pattern numbers on that instrument in playback order. Click a number twice to repeat it. Enable **Chain** to play the list in a loop. Each instrument advances at its own pattern boundaries, so a short drum pattern can repeat against a longer bass phrase.

**Copy and paste.** **Copy** captures the selected pattern. **Paste** replaces the destination, including its length and pattern automation. The keyboard commands use the same clipboard. A mono line can be pasted to another mono instrument or converted to pitched notes. Note patterns paste to compatible note instruments, and drum patterns paste within their originating drum track.

**Acid generator and scale.** On melodic tracks, **ACID GEN** writes a new sequence into the selected pattern. Melody and rhythm variations explore a family of related sequences. Pitch, rhythm, accent, and gate locks retain those aspects across generations. Generated notes are editable and generation is undoable. The top transport selects the root and scale; melodic tracks can enable **Scale Lock** independently. Changing the master scale leaves existing notes in place.

## Arrange and MIDI Editor

**Arrange** shows MIDI clips on a track timeline. Insert a Rack pattern from the track's context menu or record a performance. Select and move clips, trim or extend their edges, duplicate a selection, split with Scissors, or join with Glue. A clip can inherit its track color or have its own color through **Color** in the clip menu. Press **0** to mute selected clips as a group. Track mute and solo are separate mixer states shared with the Rack. Ctrl-click Solo to add or remove tracks from a solo group.

**MIDI Editor** opens a clip as a piano roll or drum grid. Select and drag notes, change lengths, adjust velocities, quantize, or duplicate a selection. Brush paints notes or hits; Eraser can remove several during one drag. Double-click an existing note with Brush to erase it. Toggle the active tool off to return to Arrow. Arrange and Editor remember their tools independently.

**Recording and history.** Record pattern choices and parameter movements into a take, or overdub a performance over the song. An arrangement clip carries its own note data, so editing the clip and editing the source Rack pattern are separate operations. Use Undo and Redo for clip, note, pattern, and automation edits.

## Automation

| Location | Time reference | How to edit |
| --- | --- | --- |
| Rack | Selected pattern, for one instrument and parameter | Choose the parameter and paint step values in its lane. Drag **AUTOMATION STEPS** to set that parameter's loop length independently of the note pattern and other lanes. Double-click a step to clear it, or use the context menu to clear a step, parameter, or pattern's automation. |
| Arrange | Song timeline or the automation carried by a recorded clip | Toggle **A**, choose the track or FX parameter, and use Pencil, Arrow, or Eraser to draw, move, or remove points. Continuous controls can interpolate between points; switches use stepped values. |

A red indicator beside a parameter means that track has stored automation for it. Switching to another Rack pattern changes the lane's contents. During song recording, Rack step automation is captured with the resulting clips, and manual control movements can be recorded on the timeline. Clip-associated automation travels with the clip. Each 808 and 909 voice has independent **DLY** and **RVB** automation, including voices that share a control column. Select a voice and click its send knob to open its lane. The drum **MASTER** automation menu also includes **DELAY TO RVB**, **SPRING HPF**, **SPRING RES**, **SPRING LFO**, and **SPRING RATE**. Automate RATE or the LFO switch to control the sweep. The LFO moves the filter internally and leaves the stored HPF value intact.

## Effects and signal routing

| Panel | Function |
| --- | --- |
| **DIST** | Waveshaping distortion with Amount and Shape. Use the mixer strip to route an instrument through it. |
| **PCF** | Pattern-controlled filter with 32 modulation patterns, frequency, resonance, amount, decay, and low-pass or band-pass mode. |
| **DELAY** | Tempo-synchronized echo with step length, triplets, feedback, and pan. The mixer sets each instrument's send level. |
| **REVERB / SPRING REVERB** | Click the header to choose the room reverb or convolution spring tank. Each retains its own settings. The spring uses Decay, Tension, and Pre-delay. |
| **COMP** | Compressor with Ratio and Threshold controls, per-instrument routing, and a master enable switch. |

### Drum send effects

The black **SEND FX** group contains three panels in Rack order. The navy panels hold the master effects. Drum sends and their returns are mixed before master processing.

| Panel | Controls and routing |
| --- | --- |
| **FLANGER** | Each 808 or 909 has one shared flanger. Switch **FL** on for the voices you want to sweep. Use the header selector to choose the machine, then set **DEPTH** and **SPEED**. A modulated short delay and feedback produce a resonant sweep with a narrow stereo image. |
| **DELAY** | Each voice's **DLY** knob feeds a tempo-synced wet delay. **STEPS** sets the repeat interval, **3** selects triplets, **FB** sets feedback, and **PAN** positions the return. **TO RVB** also feeds the wet repeats to Spring while preserving the delay return. |
| **SPRING** | Each voice's **RVB** knob feeds the convolution spring directly. Direct sends and delay repeats pass through the same input filter. **DECAY**, **TENSION**, and **PRE** shape the tank response. **HPF** runs from bypass at minimum to 7.5 kHz, **RES** emphasizes the cutoff, and **LFO** moves it smoothly between random targets at the selected **RATE** (0.05 to 8 Hz). |

To put spring on snare echoes, select **SD**, raise its **DLY**, leave its **RVB** at zero, and turn up **TO RVB**. Raise **HPF** to keep low end out of the tank, then enable **LFO** to hear the filter move. Bringing **TO RVB** back to zero lets the existing spring tail ring out. Older projects open with **TO RVB** at zero and both HPF and LFO off.

## Default keyboard shortcuts

Open the shortcut settings under **Options** to reassign commands. On macOS, Command is also registered for the Ctrl combinations below.

| Key | Context | Action |
| --- | --- | --- |
| Space | All views | Toggle playback |
| Tab | All views | Toggle Rack and Arrange; from Editor, return to Arrange |
| Left / Right arrow (hold) | All views | Drag / push transport timing |
| Enter | Arrange, Editor | Play from cursor |
| Numpad decimal / Numpad divide | Arrange, Editor | Return to start / toggle cycle |
| Ctrl+Z / Ctrl+Y | All views | Undo / redo |
| Ctrl+C / Ctrl+V | Rack | Copy / replace the selected pattern |
| Ctrl+C / Ctrl+V | Arrange | Copy / paste the selection |
| Ctrl+D | Arrange, Editor | Duplicate selected clips / notes |
| Ctrl+A | Arrange, Editor | Select all clips / notes |
| Delete or Backspace | Arrange, Editor | Delete selected clips, track, or notes |
| 0 or Numpad 0 | Arrange | Toggle selected clip mute |
| A | Arrange | Show or hide automation lanes |
| B | Arrange, Editor | Toggle Brush |
| Escape / Q | Editor | Return to Arrange / quantize notes |

Separate Play, Stop, Record, Arrow, Eraser, Scissors, Glue, track Mute/Solo, and pattern-number and bank commands are available for assignment without default bindings.

## Installation

The application and packages are named **Rebirth1000**. Package availability depends on the release. To run from source, follow the build steps below.

- **Windows x64:** run the Windows Setup executable or extract the portable ZIP. For the portable build, keep the supplied `disks` folder beside `Rebirth1000.exe`.
- **macOS beta:** extract the macOS package and run its included `install.sh` with Bash. It installs the application and bundled sample disks for the current user. See the [macOS package notes](installer/mac/READ%20ME%20FIRST.txt).
- **Linux beta:** extract the archive for your architecture and run `./Rebirth1000` with the disks directory beside it, or install the matching Debian package. See the [Linux package notes](installer/linux/READ%20ME%20FIRST.txt).

## Build from source

Use Git, CMake 3.22 or newer, a C++17 compiler, and JUCE 9.0.2. Windows uses Visual Studio C++ Build Tools and the Windows SDK. macOS uses Xcode command-line tools. Linux also needs ALSA, FreeType, Fontconfig, and X11 development headers; the [Linux workflow](.github/workflows/linux.yml) lists the packages.

Clone the dependencies **beside** the application checkout. The repository includes the 106 factory bank and the 808 and 909 drum cores used by the DAW. The drum cores retain the per-voice flanger, delay, and spring routing and the 909 snare smoothing. They derive from Simon Moscrop's [808](https://github.com/simozzer/Mz808) and [909](https://github.com/simozzer/Mz909) projects. The upstream repository names below intentionally retain their original spelling. From the parent directory, using Bash or Git Bash:

```sh
git clone https://github.com/w33nie/Rebirth1000-DAW.git
git clone --branch 9.0.2 --depth 1 https://github.com/juce-framework/JUCE.git
for engine in Mz303 Mz101 Mz950 Mz106 Mz7 MzPCF MzPCD; do
  git clone "https://github.com/simozzer/$engine.git"
done
cd Rebirth1000-DAW
```

Generate the 950 sample disks before testing or packaging. On Windows, run `..\Mz950\AkaiS950Synth\build.ps1 -To ..\Mz950\disks` from PowerShell. On macOS or Linux, use the .NET 8 SDK:

```sh
mkdir -p ../Mz950/disks
dotnet run --project installer/mac/MakeDisks.csproj -c Release --property:SynthRoot="$PWD/../Mz950" -- "$PWD/../Mz950/disks"
```

Configure, build, and run the sequencer, UI/shortcut, and 106 preset regression suites:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The standalone output is under `build/Rebirth1000_artefacts/Release/Standalone/`. Launch `Rebirth1000.exe` on Windows, open `Rebirth1000.app` on macOS, or run `Rebirth1000` on Linux. CMake accepts `JUCE_PATH` and individual engine path overrides. On Windows, `.\build.ps1` runs the sequencer check and builds the app; `.\build.ps1 -Release` also creates an installer and ZIP under `dist/` and requires Inno Setup 6.

## Project compatibility

**Load** and **Save** use the existing `.mzdebirth` project format. Legacy machine identifiers resolve to the renamed instruments, including second instances. Factory track names migrate to the new labels; custom names are preserved. Historical settings locations remain in use so existing keyboard shortcuts, audio settings, and projects remain accessible. Keep externally referenced sample disks available when moving a project.

## Credits and licensing

Rebirth1000 continues Simon Moscrop's [MzDebirth](https://github.com/simozzer/MzDebirth). The repository retains the original project history and attribution.

Free software under the GNU AGPL v3, as the synths it plays; see LICENSE. The DIST, compiled
from MzPCD's `Source/PCD/RebirthDist.h`, is a port of OpenRB-338's distortion, copyright (C)
2026 the OpenRB-338 authors, under the GNU GPL v3, which section 13 of each licence lets it be
combined with.

ReBirth and RB-338 are Propellerhead's; TB-303, SH-101, TR-808 and TR-909 are Roland's; S900
and S950 are Akai's; Cubase is Steinberg's; Ableton Live is Ableton's; Mixed In Key is Mixed
In Key LLC's. Rebirth1000 is an independent project and is not affiliated with any of them.
