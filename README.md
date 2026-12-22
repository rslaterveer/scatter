# SCAT-TR

A tempo-locked drum glitch effect for Logic (AU), with a VST3 as well.
Pick a pattern, turn the knob. 0 is off.

## Install

1. Unzip `SCAT-TR-mac.zip`. If your browser leaves you with a zip inside a folder, unzip that too.
2. In Finder choose Go > Go to Folder, paste `~/Library/Audio/Plug-Ins/Components` and press return.
   If the folder doesn't exist, make it.
3. Drag `SCAT-TR.component` into it.
4. The plugin isn't notarised by Apple, so macOS blocks it by default. This removes the block for
   this one plugin only. Paste it into Terminal:

   `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/SCAT-TR.component`

5. Quit and reopen Logic. It's under Audio FX > Audio Units > Robby East > SCAT-TR.

## Use

- Put it on the hats and percussion bus, not on the kick.
- Pick a pattern, set Intensity and let it run. Every bar is different. Bounce the lot and keep the bars you like.
- Intensity is roughly how many glitches you get. Some bars come out busier than others.
- Press the selected pattern again for a new take (128 per pattern). It's saved with the project.
- The same bar of the song always sounds the same for a given take, so a bounce matches playback.
- Start a bounce on a bar line and it matches what you heard, first bar included.
- Double-click the knob to switch it off.
- If you start in the middle of a bar, a glitch waits until the audio it needs has gone by.
- The grid is 4/4.

## Build it yourself, without the full Xcode

Needs Apple's Command Line Tools (`xcode-select --install`) and CMake.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target Scatter_AU

## Licence note

Built with JUCE 8, which has its own licence terms. Check them before you sell or share this.
