#pragma once

#include "port_retroach.h"

// Achievements: the glue between the game, RetroAchievements (port_retroach.h) and the on-screen
// notices. Main thread.
namespace PortAchievements {

// Once a frame: lays out the memory the conditions read and lets rc_client look at them.
void Tick();
// A game was loaded or started.
void OnGameLoaded();
// A cheat was used (an item given, a teleport...): nothing more is earned until a game is loaded.
// PortDebug::CheatsOn counts as one for as long as it holds.
void NoteCheat();
bool CheatUsed();
// The conversation with RetroAchievements, null before the user folder is known.
PortRetroAch::Client* Client();
// Why nothing can be earned with this disc or build, or empty.
const char* Unsupported();

// The notices, oldest first: the overlay takes each to show it (PortDebug::DrawAchievementToast).
struct Notice {
  PortRetroAch::Event event;
  bool sample = false;
};
Notice Sample(PortRetroAch::EEvent kind);
// With one `shown`, only what goes before it: something earned, or the next count in place of one.
bool TakeNotice(Notice& out, const Notice* shown = nullptr);
// Whether that challenge's own notice is still to come: its reminder waits for it.
bool ChallengeWaiting(const std::string& title);
// In the headset, where the overlay isn't: the notice in the game's font. Call between BeginScene
// and EndScene.
void Draw();
// Shows a sample notice (the F1 menu's Test button).
void ShowSample();

} // namespace PortAchievements
