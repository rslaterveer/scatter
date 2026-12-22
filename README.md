# SCATTER

A tempo-locked drum glitch effect for Logic (AU), with a VST3 as well.
Pick a pattern, turn the knob. 0 is off.

## Install

1. Unzip `SCATTER-mac.zip`. If your browser leaves you with a zip inside a folder, unzip that too.
2. In Finder choose Go > Go to Folder, paste `~/Library/Audio/Plug-Ins/Components` and press return.
   If the folder doesn't exist, make it.
3. Drag `SCATTER.component` into it.
4. The plugin isn't notarised by Apple, so macOS blocks it by default. This removes the block for
   this one plugin only. Paste it into Terminal:

   `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/SCATTER.component`

5. Quit and reopen Logic. It's under Audio FX > Audio Units > Robby East > SCATTER.

## Use

- Put it on the hats and percussion bus, not on the kick.
- For fills, automate Intensity: 0, up for the last half bar, back to 0.
- Each pattern has 128 variations. Press the selected pattern again to jump to another one at random.
  The variation is saved with the project and can be automated.
- Chaos changes every bar, but the same bar of the song always sounds the same. Start a bounce two bars
  before the first glitch, so it has a full bar to work from.
- Double-click the knob to switch it off.
- After you press play, or jump to a different spot in a bar, it needs one full bar before it glitches.
- The grid is 4/4. A tempo change makes it wait one bar.

## Build it yourself, without the full Xcode

Needs Apple's Command Line Tools (`xcode-select --install`) and CMake.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target Scatter_AU

## Licence note

Built with JUCE 8, which has its own licence terms. Check them before you sell or share this.
