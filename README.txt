StackFX - FL Studio VST3 (Windows)

GET THE PLUGIN FILE (no coding needed):
1. Make a free account at github.com and create a new repository.
2. Upload everything in this folder (including the .github folder) to it.
3. Click the "Actions" tab -> "Build VST3" -> wait ~10 min for the green check.
4. Open the finished run -> download "StackFX-VST3" at the bottom.
5. Unzip and copy StackFX.vst3 into C:\Program Files\Common Files\VST3
6. FL Studio: Options > Manage plugins > Find installed plugins.
   Add it from the effect slot on a mixer track.

Chain order: Clean (gate + de-esser) > Preamp/EQ (classic console style) > Tube Opto Comp > Saturate > Chorus/Width > Delay > Reverb > Output

Preamp/EQ: drive (transformer-style saturation), 18 dB/oct hi-pass (50/80/160/300), low shelf (35/60/110/220), mid bell (360/700/1.6k/3.2k/4.8k/7.2k), 12k high shelf.
Tube Opto Comp: INPUT = how hard you hit it, program-dependent release (slower when compressing hard), TUBE = warmth, GAIN = makeup.
Zero latency: nothing looks ahead, so it reports 0 samples of latency to FL Studio.
All stages start neutral, so it sounds clean until you turn things up.
