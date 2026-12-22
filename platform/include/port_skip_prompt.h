#pragma once

// The cinematic skip's "Skip cutscene?" question, as in the Echoes port: a first press of A or Start
// in a cutscene that can be skipped puts it up, a second one while it shows (3 s) skips. Drawn with
// the scan visor's own message frame (FRME_ScanHudFlat), sized to the text.
namespace PortSkipPrompt {
// Loads the box, once (CInGameGuiManager::CheckLoadComplete, behind the loading screen).
void Load();
// A press in a cutscene that can be skipped. True when it skips: the question was up, or the box
// can't be drawn (nothing to confirm, so one press skips as before).
bool Press();
void Dismiss();
bool Shown();
// CInGameGuiManager::Draw, over the playing cutscene.
void Draw();
} // namespace PortSkipPrompt
