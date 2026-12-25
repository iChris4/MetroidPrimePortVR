## 2026-12-25: the Quest controllers' buttons in the prompts

Asked for by the player: button prompts that look like the Quest controllers' buttons. While the VR
controllers have the pad, every prompt the game shows as a GameCube button is now one of theirs:
a black round button with a thin white letter, the menu button, the triggers, the grips (squeeze
marks beside the letter) and the thumbsticks with their directions and clicks. In the menus, the
map, the pause screen, the log book, the message and scan boxes, the skip prompt and the title menu,
and inside the messages: "Press (X) to turn into the Morph Ball" shows the button.

- `tools/quest_icons.py` draws them, with no font and none of Meta's artwork.
  `tools/make_prompt_glyphs.py` writes them as `textures/bindings/quest_*.dds`.
- `platform/include/vr/vr_prompt_icons.h`: which picture a control has. The PSVR2's names in a
  custom layout take the PlayStation set, the Steam Frame's D-pad the Steam Deck's. A control
  without a letter of its own (the Vive wands' buttons, the Index's left A and B) keeps its words.
- `vr_hint_text.h`, `MenuControl`: which control does what a menu's GameCube button does. It is the
  player's own layout, so with a custom one the prompts follow.
- A picture in a message is a texture id of the port's own (`DEAE0xxx`, on no disc): `CTextParser`
  makes a clear texture for it, and `PortPrompts` puts the icon on.

"Button glyphs" set to one set by hand still wins, and Original Experience shows the game's art.

The title menu's "Exit Game" is a held Z, which no VR control pressed there. B does now, held for
the same 1.5 s, and the line reads "(B) Hold to Exit" (`platform/include/vr/vr_exit_hold.h`; a
custom layout's own way back). A tap of B is still B. The right stick's click, tried first, was cut
at the edges and nothing said it had to be held.

The row under the pause screens is straight in VR (`PortStraightenButtons`, `CPauseScreen.cpp`). The
game bends it with the panel and draws START bigger than A and B, all three hanging below their
line, which three round buttons alike made plain to see. They now have one size, each in the middle
of its bracket, over its name.

A trigger or a grip in a message is named with its picture after the name: "Press and hold the left
trigger (L) to lock on. Release (L) to stop." The second time, and where the game gave no verb, the
picture stands alone: "Use the Beam (R) to open doors." The first version had the names in words
only, which the player missed at the frigate's first door. The sticks stay in words.

Checked in the stand-in headset: the HUD's hints, two message boxes, the map, the three pause
screens, the skip prompt, the frigate's tutorial, the title menu, and B there tapped and held.
`ctest -L port`: the four known failures. Tests: `port_vr_prompt_icons_tests`,
`port_vr_hint_text_tests`, `port_vr_exit_hold_tests`. Confirmed by the player in the headset
(2026-12-25).

## 2026-12-25: hints, item boxes and descriptions in the VR controls' words

The game's messages show the GameCube pad's buttons as pictures. While the VR controllers have the
pad they now name what does the same in the headset, with the player's own settings: either hand,
JUMP, the near-head gesture or the quick panel, the dodge flick, a custom layout, Vive or Index
controls. "Tap A or push the right stick up to jump.", "Hold B and point the cannon left to switch
to the Plasma Beam.", "Press the right grip (R) to fire." The frigate's hints, the item boxes, two
scans, the frozen message and the inventory's descriptions: 77 strings.

- `platform/include/vr/vr_control_names.h`: what a control is called and which one does what, from
  the settings. The scan tutorial's five messages use it too.
- `platform/include/vr/vr_hint_text.h`: puts the names in the place of the pictures, with the words
  around them made to fit ("press", "push", "hold ... and point"). A few messages have no matching
  control and get words of the port's own: jump, aiming high, the dash, the map.
- `platform/include/vr/vr_hint_table.h`: the strings, by table and place. The port holds no text of
  the game's. `CStringTable::GetString` asks for them (`PortVr::VrHintText`), so every screen that
  shows one follows, and the log says each new wording ("[vr] hint").

English only: a text in another language keeps its words and gets pictures of the headset's buttons
(the entry above). The flat game and Original Experience keep the game's.

A visor picked without the D-pad now counts as its button (`PortVisorPicked`) from the moment it
shows, not from the start of the change: letting go of a quick scan ends the scan and starts the
change in one update, before the relay that ends a tutorial after a scan has run.

Checked over every listed string of the USA disc in seven layouts, and in the stand-in headset: the
frigate's hints, the longest item boxes (four lines fit), the Scan Visor's page of the inventory,
the scan tutorial, left-handed, and the flat game with its own text. `ctest -L port`: the four
known failures. Tests: `port_vr_hint_text_tests`, `port_vr_scan_tutorial_tests`. Confirmed by the
player in the headset (2026-12-25).

## 2026-12-25: the frigate's scan tutorial in the VR controls' words

The five messages that name the pad's D-pad, L or A now say what the headset's controllers do
(`platform/include/vr/vr_scan_tutorial.h`, asked by `CScriptHUDMemo` with the string table's id):
the quick scan with the near-head gesture on, the quick panel without it, a custom layout's own
controls, either hand. The wording is the port's. English only: a text in another language, the
flat game and Original Experience keep the game's. The HUD has room for three short lines.

The tutorial moves on by `ControllerAction` objects waiting for the visors' D-pad press, which the
quick scan and the quick panel never make. While the VR controllers have the pad, a visor on its
way up counts as its button (`CScriptControllerAction`, `PortVisorPicked`). The same object waits
for the Thermal Visor in one Phendrana room.

Two messages are left out where the quick scan has made them pointless: the way back to the Combat
Visor once it is up, and how to scan right after a scan.

Checked in the stand-in headset (rooms D1241219, 31C44B23, D16B26D0), the log says each message;
on the flat screen the texts and the D-pad steps are the game's. `ctest -L port`: the four known
failures. Tests: `port_vr_scan_tutorial_tests`. Confirmed by the player in the headset
(2026-12-25). The frigate's other messages (jump, lock-on, Morph Ball, missiles) still show the
GameCube pad's buttons.

## 2026-12-24: JUMP: the right stick, the A button or both

Asked for by the player: a choice of what jumps on foot, the right stick pushed up, the A button,
or either of them. There was only the VR menu's A BUTTON JUMP, which took the stick's jump away,
and neither launcher showed it.

It is now JUMP in the VR menu's CONTROL tab: RIGHT STICK UP, A BUTTON or BOTH, which is the default
since the player tried it. "Jump" is in the PC and Quest launchers above "Morph Ball jump", and in
the F1 window's VR tab. With the cannon in the left hand the button is X, and the stick is the one
that looks. A custom controller layout uses its own two jump controls, as before
(`platform/include/vr/vr_jump_control.h`).

The setting keeps the switch's name in the file, `vr_combat_jump_use_primary_button`, and its 0
and 1; "both" is new. Older files and an imported PrimedGun.ini keep their meaning, so a player who
has settings from before keeps the stick alone until JUMP is changed.

The A button also closes the message boxes. Held on past that it made her jump as play went on; it
now has to be let go first (`JumpControl::ButtonGate`).

Checked on the PC in a stand-in headset (Tallon Overworld, room B9ABCD56): in each of the three
settings the stick and the button were pressed in turn, and she jumped with the ones the setting
names and no other. The VR menu shows the row, X BUTTON with the cannon in the left hand. Tests:
`port_vr_jump_control_tests`, and the launcher's and the menu's. `ctest -L port`: the four known
failures (VR menu, launcher, arm IK, settings index). Confirmed by the player in the headset
(2026-12-25), before the default and the held button changed.

## 2026-12-24: The near-head gesture's switch in the Quest launcher

The Quest launcher had the near-head visor gesture's sliders but no switch for it, so it could only
be turned on in the VR menu. "Near-head visor gesture (optional)" is now above them, as in the PC
launcher and in Echoes' Quest launcher, with a line on the stick and the quick scan.

"Off-hand visor wristband" is gone from the same list: the floating six-button panel replaced the
wristband on 2026-12-10, and nothing in the game reads that setting any more.

## 2026-12-24: Recenter, A on the scan text, quick scan

Three requests by the player, the same in both PrimedGun forks.

**RECENTER in the VR menu.** The Quest recenters with its own button; on a PC that depends on the
runtime. The menu's title row now has RECENTER on every tab, on PC and Quest. The button is not
where the player should look, so it counts down three seconds first ("LOOK AHEAD 3"), also with the
menu closed again. Then the game's forward is where the head faces, and its place and height the
head's, as after the Quest's own. The F1 window's VR tab has the same button, without the wait.

The application's reference space is made again with its origin under the head
(`platform/include/vr/vr_recenter.h`, `OpenXRIntegration::ServiceRecenter`), so the world, the
anchored screens and the floating menu follow at once. That happens between two frames with none in
flight: one is finished first with pipelined rendering. A calibrated height moves to where the head
is and is still kept across the menus. When the headset recenters by itself afterwards, the app's
own offset is dropped. `OpenXRRequestRecenter` existed before, but nothing called it and it moved
the place only.

**The A button on a scan's text.** The game shows its A there and reads the pad's, which on the VR
controllers is the cannon's trigger. While the text is up, the A button now turns it too (a custom
layout's Confirm); the trigger still does. A press made for the text does nothing else until it is
let go, so it cannot make Samus jump (`platform/include/vr/vr_scan_text.h`).

**A quick scan at the head.** With the near-head visor gesture on, scanning took the stick to the
left, a wait, and then the trigger. The off hand's trigger pressed at the head now does it all
(`platform/include/vr/vr_quick_scan.h`): the Scan Visor comes up, the first thing to scan is locked
as soon as the visor is there, and another when that lock ends. The hand may come down meanwhile.
Letting go returns to the Combat Visor at once, also in the middle of the change. Shooting ends it
as it ends the Scan Visor, and the trigger is a lock-on again. `CPlayer::UpdateVisorState` takes the
visor from the pad code; the lock-on toggle option stands aside meanwhile. Trigger presses away from
the head are what they were.

Checked on the PC in a stand-in headset (Tallon Overworld, room B9ABCD56): the Scan Visor 0.22
seconds after the press and the lock at 0.28, the Combat Visor 0.25 after letting go. A on the
text registers as the pad's A (that scan has one page), and held while the text closed it did not
jump. Head turned, moved and lowered, then RECENTER: the view is the one from before, and again
after the headset's own. The same with the lock-on toggle on and a custom layout that has Confirm
on the jump button; the gesture's stick still picks visors. RECENTER on the title screen moves the
virtual screen and the floating menu in front of the player. Tests: `port_vr_quick_scan_tests`,
`port_vr_scan_text_tests`, `port_vr_recenter_tests`, and the menu's. `ctest -L port`: 218 of 222,
the four known failures (VR menu, launcher, arm IK, settings index). No new draws. The player
confirmed all three.

## 2026-12-24: The radar turns with the head

Asked for by the player: the radar on the headset's HUD turned with Samus's body only. With the head
turned, an enemy straight ahead was still shown at the place it has from the body.

`CHudRadarInterface::Draw` takes its heading from the game camera, which keeps the body's facing in
the headset. It now asks for the head's (`PortVr::VrMapPlayerYaw`), as the minimap already does, so
up on the radar is where the player looks, also when looking up or down. Echoes has the same change.
The flat game is unchanged. Morph Ball has no radar.

Checked on the PC in a stand-in headset (Tallon Overworld, room B9ABCD56, next to Space Pirates):
the blips turn with the head at 60, 90 and 180 degrees, also looking down, and with the body turned
60 degrees one way and the head 60 the other the radar is the same as straight ahead. No new draws,
so the shader list is unchanged. The player confirmed it on PC.

## 2026-12-24: Grapple icons keep their size all round the player

Found in the Echoes fork while its Echo Visor puzzle icons were fixed, and the same here: in VR with
cannon targeting off, a grapple point's icon shrank as the body turned away from it, to a dot at the
player's side, and was drawn upside down past it.

The icon already faced the head (`CCompoundTargetReticle::DrawGrapplePoint`), but its size came from
the body camera's forward depth, which is zero at the side and negative behind.
`CalculateClampedScale` measured from the head only in the Scan Visor or with cannon targeting on; a
new argument, set for the grapple points, asks for that in every case. Combat reticles keep their
size rule, and the flat game is unchanged.

Checked on the PC in a stand-in headset (Tallon Overworld, room B9ABCD56), with the head on a
grapple point while the body turned away by up to 170 degrees: half the size at 80 degrees and a dot
at 100 before, the same icon in every picture now. The arithmetic is covered by
`port_vr_look_scan_tests`. No new draws, so the shader list is unchanged. The player confirmed it in
the headset.

## 2026-12-23: The free arm is black inside too

In VR the arm that holds no cannon showed the scenery through itself: it dissolves toward the elbow,
and its inner side was never drawn. With the forearm behind the cannon black inside, the player
asked for the same on this arm.

`platform/include/vr/vr_arm_draw.h` now draws both arms in one order: black inside, a short soft
edge of it, then the armour, solid and dissolving. `CGunWeapon.cpp` and `OffhandArm::Render`
(`platform/vr/vr_offhand.cpp`) call it. Only the forearm goes on hiding what is behind it past the
black: on this arm that cut pieces out of the hand.

A bent wrist pushes the back of the hand into the forearm, where it showed inside the black.
`platform/include/port_offhand_plug.h` closes the inside of the forearm before the wrist when the
model is loaded: a face across the flattest closed ring of the model's own edges, 17 to 28 cm from
the elbow, that looks toward the hand, so that it is black from the elbow. It uses the model's own
corners and bones. A replaced model is left alone, as before.

In the Thermal Visor the inside is drawn with the plain model, and in the X-ray Visor in white,
which is dark there, as behind the cannon. Always on in VR, in every suit and for both hands, with
no setting; the flat game is unchanged. The same in both PrimedGun forks.

Tests: `port_offhand_repair_tests` (a made-up arm with and without a ring, and every arm model of a
disc given as a folder: each gets its plug, and nothing else changes). Looked at on the PC with a
temporary test pose, from the elbow with the wrist bent four ways, in the Power, Varia, Gravity,
Phazon and Fusion Suits, mirrored, in the Thermal and X-ray Visors and across the cannon.

The shader list has the draws of the player's last session, with the X-ray Visor's black inside of
the forearm, and this arm's new draws from the PC captures: 10084 to 10189 rows. The player
confirmed it in the headset, in both games.

## 2026-12-23: the arm cannon seen from behind, in the headset

Reported by the player, with a screenshot: from behind, one looks through the arm cannon's round
opening at its bright lining. On a television the suit's forearm plugs into it and the camera never
gets there. In VR that forearm dissolved within 8 cm behind the cannon, and it is an open, one-sided
tube, so it hid nothing. The player asked for more of the forearm, dissolving toward the elbow like
the other arm's, with a dark hollow inside.

`CGunWeapon`'s `PortDrawFadedCannonArm` now shows up to 20 cm of the forearm behind the elbow point
(less for a suit whose model is shorter), solid for 55% of it, then dissolving: the other arm's
rule. The arithmetic is in `platform/include/vr/vr_cannon_arm.h` and follows ARM / CANNON SIZE and
the world scale. The inside is the same model with its culling turned over
(`PortVr::ModelInsideScope`, which toggles, as left-handed play turns it already), drawn with the
engine's own black material, in the Thermal Visor too, where the arm itself only adds light. The
X-ray Visor's palette turns the picture around and made that black its brightest white, so there the
inside is drawn flat white, which comes out dark. The black ends just past where the arm starts to
dissolve: carried on to the end it read as smoke round the arm. From there to just past the arm's
end the inside writes depth alone.

All of the inside comes before any of the outside. The edges of the armour's plates and grooves are
outsides as well, and in the first version, tried by the player, bits of them showed in the black.
What is drawn after the forearm's invisible inside is cut by it, so the free arm is drawn between
the cannon and the forearm: `CGunWeapon::PortSetBeforeForearm` lets `CPlayerGun::Render` do it at
that moment. Before the cannon it would lose its own dissolving half against it.

`platform/include/port_cannon_arm_close.h` closes the forearm when it is loaded, after the mirroring
of `port_cannon_repair.cpp`: the slit along the underside, a hairline in the Power Suit's arm and 3
cm wide in the others, the cuts between the plates of the Varia, Gravity and Phazon arms, and the
front that plugs into the cannon, with layers turned away from each other, so that it is black from
the elbow and through the cannon alike. The layer seen from the elbow is a cup 1.2 cm deep in the
model, clear of the cannon's own edge, which flickered through a flat one. It narrows with the arm:
a straight one stood out of the skin by up to 3.5 mm, which the player saw as black rectangles on
the Fusion Suit, the one arm without dark ribs there. A black collar goes on into the cannon: a shot
kicks the cannon back from the forearm, and its lining showed as a yellow line in the gap. All of it
is derived from the loaded model, with its own materials; a replaced model is left alone, as before.
The new faces cost at most 230 triangles.

The small grey triangle behind the cannon was the gun motion's model, a 1 cm placeholder that the
game draws where the forearm starts and its camera never sees. In VR it is not drawn.

The hologram of a beam change has a forearm of its own, longer than the cannon, and the two forearms
showed through each other: the messy part of the effect the player reported.
`platform/include/port_cannon_hologram.h` takes it out of the loaded model, by its bone, so the
hologram is the cannon and ends where the cannon does. In VR the hand inside it, an opaque dark
shape there, is drawn in the X-ray Visor only, as Remastered does.

In VR the forearm is also drawn while Samus grapples and while the cannon is raised or lowered, when
the game leaves it out: the cannon stays in the player's hand, and its back would be open again.

The same in both PrimedGun forks, in every suit and for both hands, with no setting; the flat game
is unchanged. In the Thermal Visor the forearm is now drawn at the elbow point in VR, as in the
other visors; retail draws it at the gun. The Dread cannon has its own closed end.

Tests: `port_cannon_repair_tests` (a made-up tube with a slit and with cuts, a made-up hologram, and
the models of a disc given as a folder: nothing stays open but the elbow end) and
`port_vr_cannon_arm_tests`. Looked at on the PC with a temporary test pose, from behind, below and
the side, in the Power, Varia and Gravity Suits, mirrored, in the Thermal and X-ray Visors, during a
beam change, while firing and with the free arm behind, beside and over the cannon. The shader list
has the new draws from a desk run on a Quest 3 through every suit and visor and both hands (9886 to
10084 rows, with what play had recorded since). The player tried it in the headset and found it
working and looking good in both games. The narrower cup came after that. The player confirmed all
of it in the headset, in both games.

## 2026-12-23: a helmet all round the view in the headset

Asked by the player, with a mock-up: the helmet in the headset covers barely anything, and one that
really goes round the view could be a comfort option for motion sickness. The games model only the
strips of the helmet a television shows, cut off a little past the picture's edges. CALIBRATION's
VISOR HELMET (`vr_visor_helmet_enabled`, in F1 > VR and both launchers too) now shows a helmet that
goes all round, or none; it stays off by default. The flat game keeps the frame the game came with.
For a while the headset could choose that frame as well; the player found OFF and ON enough.

`platform/include/vr/vr_helmet_shell.h` (the same code in both games) builds the missing parts at
run time out of the loaded models, so nothing of the game's art is in the repo. Both helmets are
strips of an upright cylinder about the head. The rims, the glow and the lights cut off at the sides
go on round it, the brow closes into a dome over the head, the cheek pieces go on down and close
under the chin, all in the models' own materials, with the panels' painted outline drawn on from
where the texture leaves it. Open stay the visor's sides and the gap between the cheek pieces, as in
the mock-up. About 7,000 triangles in Prime 1, 5,000 in Echoes.

`platform/vr/vr_helmet.cpp` makes them into models on the originals' materials and textures, which
`CGuiModel` draws in place of its own, with its own lights, colours and opacity. A frame whose
models don't have the helmet's shape (a mod's) is left as it is and logged ("[vr-helmet] ...").

Aurora has a new stereo route for it, AURORA_STEREO_ROUTE_HELMET: like HEAD_LOCKED, the HUD's, and
with the HUD's offsets, but with a size and a distance of its own (`aurora_set_stereo_helmet`).
HEAD_LOCKED multiplies the depth by the distance, which would put the parts beside the head in front
of the near plane; this one divides the eyes' offset by it, which looks the same and leaves the
depth alone. The full view takes no HUD lag, shake or bob: a frame that stays still with the head is
the point.

HELMET DISTANCE and HELMET SIZE, under VISOR HELMET, in F1 > VR and in both launchers, place it
(`vr_visor_helmet_distance` 0.025, `vr_visor_helmet_size` 0.8, the player's choice, about 35 cm in
front of the eyes). They are the HUD's two factors: equal values put the helmet and the HUD
together. The first version stood at 42 cm, too close for the player beside a HUD at 1.3 m; the
second followed the HUD, and at no distance looked right with the arm cannon: the helmet is drawn
over the cannon, while the eyes saw it behind. Nearer than the cannon it is where it is drawn, and
the HUD can stay where it reads well, so the player asked for a size and a distance of its own. The
nearest is 0.01, some 14 cm in front of the eyes and 11 cm beside them, in steps of 0.005 under
0.05. The smallest size, 0.5, keeps the eyes inside the shell even there. RESET TARGETING puts both
back. The page has fourteen rows now, the most that stay clear of the page buttons.

HUD DISTANCE goes down to 0.03 now (`kHudDistanceMin`, about 40 cm; 0.10, 1.3 m, was the nearest),
by hundredths under 0.10: asked by the player as well. HEAD_LOCKED shrinks the HUD's depth with its
distance, which at 0.03 would bring its widgets to the HUD camera's near plane. So the depth stops
at a tenth and the eyes' offset grows for the rest (`head_locked_distance`), as for the helmet; from
0.10 up nothing changes. The 3D map's near plane follows, as the map grows out of the minimap.

The scan visor draws the hands and the wrist buttons last, over a cleared depth, so that its lens
doesn't magnify them. The full view waits for them there: it goes round the hands, as elsewhere.

VISOR HELMET now works here at all: like the launchers' box it changed nothing, the pause menu's
Hide Helmet did. While the headset runs, both are one switch (`vr_visor_helmet_enabled`), and the
screen's own `hide_helmet` is left alone. A helmet brought back earlier with the pause menu has to
be switched on once more.

The player then looked closer and found two flaws. At HELMET OPACITY 50 % lines ran over the helmet:
the new parts overlapped each other and the model a little to hide the gaps between them, and what
is drawn twice is darker when seen through. And the drawn-on outlines met the painted ones in a
step. Now the parts share their corners with each other and with the model, on the model's own
facets, so nothing overlaps and nothing is left open; the game's folded rims are the only place with
more than one layer (seen through, a thin dark line along the cheeks' rim in Prime 1, in the flat
frame too). Each outline starts on the joint, with the painted line's lean.

Checked: the `port_vr_helmet_shell` test (the extension on a made-up helmet: closed, one layer, no
open edge between two parts, the outline on the joint, nothing in the visor's opening); both games'
own models drawn on the PC from the eyes' places at every distance and size the settings allow, with
no gaps; captures of both eyes on a Quest 3 of this version, whole and at about half opacity, at 72
FPS; and of the earlier ones: the four visors, the pause menu, a HUD message, the helmet switched on
and off in play, 72 FPS with about 0.5 ms more GPU time than without the helmet. The scan visor's
hands behind the helmet were seen in Echoes only, whose code is the same. The menu's rows and the
stereo arithmetic have tests. The player has confirmed the helmet in the headset, with its own
distance and size, the nearer HUD, the single layer and the new joints; not yet the row's two
choices and these defaults.

## 2026-12-22: dodging with a flick of the off hand's controller while locked on

Asked by the player: locked on, flick the left controller to dodge, with a VR menu option. CONTROL
page 1 gets LOCK-ON DODGE FLICK after MORPH BALL JUMP, on by default; F1 > VR and both launchers
have it too (`vr_dodge_flick`), and RESET CONTROLLER and the launchers' Reset Controller put it
back.

A flick in any direction makes the game's own sideways dash, the one a jump tapped while strafing
makes, to the side the stick is pushed. In the first version the flick's own direction picked the
side; the player tried it in the headset, found it not precise enough and asked for this one. The
game's limits stay: locked on to a target, on the ground, not against a wall, the stick to a side
past the dash's threshold (at rest or straight ahead nothing happens). Unlike the jump's dash, the
stick may be pushed further forward than to the side. A flick counts for 0.2 s, for the stick to get
there or for Samus to land. It reads the hand without the cannon, so the right one for a left-handed
player. It does nothing while the VR menu or the quick panel is open, with the hand at the head (the
visor gesture), or locked on to a grapple point.

`platform/include/vr/vr_dodge_flick.h` (the same code in both games) finds the flick in the
controller's own angular velocity: its nose turning at 5 rad/s, whichever way; rolling the wrist
does not count. In that first test, on a limit of 6, the flicks that counted turned at 6.0 to 10,
those that did not at 5.1 to 5.8, and the hand's way back at up to 4.8. The swing back must not
dodge again: nothing counts for 0.5 s, and then the hand has to settle first. The log has each flick
with its speed and the stick ("[vr] dodge flick: ..."), one that found no dash to make ("not used")
and a swing that came close ("no dodge").

`CPlayer::ComputeMovement` takes the request (`PortVr::VrTakeDodgeFlick`) beside the Dodge action's.
New console command: `dodge flick`, the same request without a headset. PC, flat, locked on to a
frozen Sheegoth: it dashed to the stick's side, left, right and forward-left, also with the stick
pushed just after the flick; with the stick at rest or straight ahead, or without a lock, nothing.
`port_vr_dodge_flick_tests` covers the detector. `ctest -L port`: 213 of 217, the four known
failures (VR menu, launcher, arm IK, settings index). The player confirmed this version in
the headset.

## 2026-12-22: SKIPPABLE CUTSCENES in the VR menu

Asked by the player, as in Echoes. CONFIG's last page has the setting F1 > Game > Cutscenes has
(`skippable_cutscenes`, off by default, saved with the others): on, every cutscene can be skipped,
also the ones not seen yet and the ones retail never lets you skip. The row reads "NEXT ROOMS":
a room is patched for it as it loads, so the one the player is in keeps what it has (DEBUG >
TELEPORT > RELOAD ROOM loads it again). Original experience holds it off and a randomized game on;
the row says which and takes no click. RESET CONFIG leaves it alone.

`port_vr_menu_tests` has checks for the row, but stops before them at a check that was failing
already (the calibration page's row count). A copy that goes on past a failure passes all of them
and fails three older ones, all on that calibration page.

Also run, after a crash on resuming a fight in Echoes: the 9 boss fights of the menu, each saved
and resumed twice on the PC. None crashed.
`ctest -L port`: 212 of 216, the four known failures (VR menu, launcher, arm IK, settings index).
The player confirmed it in the headset.

## 2026-12-22: Meta Ridley's animation no longer jumps between ticks

Reported by the player after the camera entry below: in the same cutscene Ridley's movement looked
jittery. His flight is in his animation, not in his actor's position, and three things made the
drawn animation or the camera jump:

- The pose blend took every wing beat for a new animation. A bone that moved more than 4 units in a
  tick counted as a cut and the whole body was drawn unblended; the wing tips move 4.0 to 4.8 at
  each beat. A step now also has to be over three times the bone's step before, as for the actors
  since issue #99 (`PortPoseBoneCut`).
- A pose is only built when it is drawn, so a frame that covered two ticks (under 60 FPS) had no
  pose of the tick before and drew the newest one, up to a tick ahead of the blended camera. It now
  blends from the pose of up to 4 ticks ago, at the same moment as the camera (`PortPoseSpan`,
  `PortPoseBlend`).
- The riding camera itself moved unevenly on such frames. A script actor in a cutscene is drawn even
  with its bounds off screen, where `CActor::PreRender` poses nothing (retail does the same), so the
  draw kept the bones of the last locator read and the next tick's read returned them. With one draw
  per tick that is a steady lag; with none it is not. `CScriptActor::PreRender` now poses the actor
  it un-clips. The camera reads its bone one tick earlier than on the console.

Echoes has the first two (same code); its pose cache has one flag and is always current, so the
third isn't there.

PC, flat, the whole arrival, measured as Ridley's place in the picture against a smooth path (1920
wide). At the headset's rates (60 ticks, 72 FPS) the blend was refused on 18 ticks and now on 1, the
real cut. Two ticks to one frame in four: the shot with the riding camera was off by 5.8 and 4.6 px
(rms), now 0.2 and 0.4; the pose alone was up to 30 px off before. What is left is the first frames
of a shot and Ridley flying through the camera. The player confirmed it in the headset.
`ctest -L port`: 212 of 216, the four known failures (VR menu, launcher, arm IK, settings index).

## 2026-12-22: a cutscene camera on an animated bone no longer swings between ticks

Reported by the player with a Quest recording: in Meta Ridley's arrival (Artifact Temple) the view
shook wildly for the whole of one shot. In the recording the picture jumps back and forth with the
beat of the 72 Hz display against the 60 Hz simulation.

That shot's camera rides on a bone of an animated object: a script function sets it there early in
each tick, at the bone's rotation, and `CCameraManager::Update` aims it at Ridley later in the tick.
`Update` read the pose to blend from at its own start, so each tick blended from the unaimed pose
(about 20 degrees off) to the aimed one, and the position not at all. It now blends from the pose
the last tick ended on, which is what the screen last showed (`PortSnapshotFromLastTick`,
port_presentation_rules.h); without one (a tick skipped the update) it reads the live camera as
before. A camera made current earlier in the tick counts as a cut. Echoes had the same code and has
the same fix.

Any presentation between ticks showed it: the headset, and the flat game with an uncapped frame
rate. PC (flat, 72 FPS), the whole arrival: that shot's view turned 3747 degrees over 431 frames and
turned back 204 times; now 196 degrees and never back. The other shots are as before. The player
confirmed it in the headset. `ctest -L port`: 212 of 216, the four known failures (VR menu,
launcher, arm IK, settings index).

## 2026-12-22: skipping a cutscene asks "Skip cutscene?" first

Asked by the player, who knows the box from the Echoes port. While a cutscene that can be skipped
plays, A or Start (A or Y on the headset's controllers) now puts up "Skip cutscene?" and a second
press within 3 s skips; before, one press skipped at once. The box goes away on its own and with the
cutscene. One that can't be skipped (not yet seen, with `skippable_cutscenes` off) shows nothing.
On the TV as well as in the headset.

- `platform/port_skip_prompt.cpp`: the box is the scan visor's message frame (`FRME_ScanHudFlat`),
  in a copy of its own, with only its text, bracket and A button, the bracket resized to the text
  (`port_skip_prompt_math.h`, from Echoes' port_game_ui). Its resources come through
  `CResFactory::PortBuildNow`, not the factory's load list, which is keyed by id alone: the game
  loading the same one would end up sharing it. No frame, no question: one press skips.
- `CMFGame.cpp` asks or skips on the press; `CInGameGuiManager.cpp` loads and draws the box. In the
  immersive view it stands on the message boxes' held (or floating) screen.
- `MP_SKIP_CUTSCENES` and the test runs' fast cutscenes don't ask.

PC (flat): the Parasite Queen's intro asked on A and skipped on the second; Thardus' asked on Start,
the box left after 3 s with the cutscene still playing, and A asked again. Neither run needed a
pipeline the shipped lists lack. The player reported it working in the headset.
`ctest -L port`: 212 of 216, the four known failures (VR menu, launcher, arm IK, settings index).

## 2026-12-22: the headset menu's DEBUG tab gets a CHEATS page

Asked by the player in Echoes: cheats were mostly on the desktop's F1 overlay only. DEBUG's second
page is now CHEATS, before TELEPORT, in both games. Here: infinite Missiles and Power Bombs (a row
each), Phazon Beam, moon jump, boost anywhere, steer while boosting; its last two rows open lists
that give or take the upgrades and the artifacts one by one. Invulnerable, full health and grant
everything stay on the first page.

- `vr_menu.h` (the same change in both games): `View::cheats`, `upgrades` and `keys` hold the rows,
  the game fills them, and `Actions::SetCheat` / `SetItem` carry the clicks. TELEPORT is page 3.
- `debug_ui/cheats.cpp`: F1's upgrade and artifact lists are now `PortDebug::CheatUpgrades` and
  `CheatArtifacts`, and `CheatSetItem` gives or takes one (an artifact lights its temple totem), so
  F1 and the headset share them. The Phazon Beam is a saved setting, the others last the session.
- The Original experience and Archipelago hold off what they hold off on F1: the row says which and
  takes no click.

Left on F1: the ammo and Energy Tank counts and the Boost Ball multipliers. PC and Quest builds.
`ctest -L port`: 211 of 215, the four known failures (VR menu, launcher, arm IK, settings index).
`port_vr_menu_tests` stops at an older check of the calibration tab, before its DEBUG tests; run
alone, those and the new `TestCheats` pass. The player reported it working in the headset.

## 2026-12-22: a boss fight's start trigger switches off as on entry

Echoes' debug menu fights showed it (Quadraxis: a world stuck white after the intro; the Spider
Guardian's intro played twice): the menu fires a fight's start trigger, its Entered connections,
but a trigger that deactivates on entry also switches itself off (`CScriptTrigger::Touch`), and the
fired one stayed on, so walking into it later started the intro again. `Fire`
(platform/port_boss_fight.cpp) now sends the trigger Deactivate as Touch does when
`x148_26_deactivateOnEntered` is set. Seven fights here start on a trigger's Entered state.
PC (flat), from the menu: Parasite Queen 00190053, Thardus 00180074 and Omega Pirate 001A02B0
deactivated, each fight started. Not yet tried in the headset.
`ctest -L port`: 211 of 215, the four known failures (VR menu, launcher, arm IK, settings index).

## 2026-12-21: the player's boss fights from the debug menu; list 9886 rows

The player started fights from DEBUG > TELEPORT > BOSS FIGHTS in two sessions: the Incinerator
Drone (Burn Dome), then Hive Totem, Flaahgra and Thardus. Starts: 4917 and 4921 pipelines ready
9.8 s and 10.3 s after startup, 0 Dawn misses. In play: 30 new pipelines (15 draws, each mono and
MultiviewClip): 24 in the Thardus fight (Quarantine Cave), 4 Incinerator Drone, 2 Flaahgra, none
in the Hive Totem fight; 0 late misses, 317 skipped draws. The tour's boss steps cover each
fight's start only (`tools/quest_shader_tour.py`); these draws come later in the fight. Each differs
from a list row in one to nine bytes: alphaUpdate on with dstAlpha 255 (2764-2767, 2786),
depthUpdate (2785), blend factors (2752, 2756), colour channel 0 lit or unlit (2420-2428), TEV
stage bytes, byte 2524, or the vertex format (Burn Dome).

List: the 9835-row list and the player's export (`build/usertest1221b-export`, with both logs),
9886 rows (33 new, 16 EyeClipImmediate twins, 2 eye rows of screen-only mono rows); all 30 are in
it; `check` clean. `ctest -L port`: the same four failures (vr_menu,
launcher, arm_ik, settings_index).

## 2026-12-21: the elevator ride follows the cinematic-screen setting in the headset

Reported by the player: with Cinematic cutscene on the VR screen off, an elevator's ride between
worlds still played in 2D on the virtual screen (both games; Echoes' portal ride had the same
cause, fixed there the same day). An elevator's world change draws no world: the game flow quits,
and `CMFGameLoader` draws `CWorldTransManager`'s ride (Samus on the platform) while the next world
loads. `main.cpp` takes the world drawn by the last frame for "in game", so those frames read as
the front end, which the policy puts on the virtual screen.

`CWorldTransManager::PortVrWorldTeleport` says that an elevator's world change is under way: its
ride (`kTT_Enabled`), or under Elevator Ride > Skip the black that replaces it. It holds until the
new world's game flow ends the transition on its first tick. While it does, `main.cpp` reports a
frame that would be the front end as a cinematic, as the elevator's scenes on either side are, so
the cinematic-screen setting decides where the ride plays: off, both eyes see it from the ride's
camera (its cinema bars are already dropped in the headset, `CCameraFilter`). The new world's first
frame draws the world after a frame that did not; it keeps the ride's mode, as do 8 frames at most
should the world take longer to come. Text transitions (the world's name on black, a load from
the title) stay on the virtual screen.

`MP_DEBUG_VR_MODE=1` prints each change of the mode reported (`[vr] game mode N`, with whether the
last frame drew the world and the elevator flag). On the PC desk game, Tallon's Transport to Chozo
Ruins West (`MP_BOOT_WORLD=39F2DE28:11A02448`, `send u22 SetToZero`) and back: 2 (in game), 4
(cinematic) from the first frame the world was not drawn, with the elevator flag, then 2 in the
other world, and no 1 (front end), with the ride and with Skip. The boot's own 4 is the room's
arrival cutscene (world drawn, flag 0). `ctest -L port`: only the four known failures. The player
confirmed it in the headset.

## 2026-12-21: the Morph Ball jump on the VR controllers (flick, jump button, both)

Asked by the player after their 12-21 run: Echoes in VR had no Morph Ball jump, and the jump should
be a flick of the right controller, as Metroid Prime Trilogy's Wii Remote flick. The VR menu's
CONTROLS page 1 gets MORPH BALL JUMP after A BUTTON JUMP: NONE, FLICK (the default), JUMP BUTTON or
BOTH; the F1 VR tab has the same as a combo, saved as `vr_ball_jump` (none, flick, button, both).
The jump is the port's Spring Ball (a bomb jump without a bomb, keeping the roll), so Morph Ball
Bombs are still needed for it (a connected Archipelago seed's rule decides that, as before).

- FLICK: the weapon hand's controller (the right one unless the cannon is in the left hand) snapped
  up: its nose pitching up faster than 6 rad/s about its own right axis (the gyro flick's default
  rate), or the controller jerked up faster than 1.6 m/s, both from the runtime's own velocities of
  the grip (XrSpaceVelocity). One flick springs once: the hand has to settle under 2 rad/s and
  0.6 m/s before the next one counts, and a motion already under way when the ball forms does not
  count. Morph Ball only, and not while the VR menu has the controllers (the OpenXR snapshot's new
  `withheld`). A flick asks the game for one Spring Ball through the request the gyro flick and the
  Spring Ball action make (`PortDebug::RequestSpringBall`, 0.12 s), so a flick just before the ball
  lands still springs. A first version held the C-stick up for 0.15 s instead; the request does not
  depend on how the ball scales its stick. Each flick logs `[vr] morph ball flick: pitch <rad/s>,
  rise <m/s>`, to tune the two rates from a headset log.
- JUMP BUTTON: the right stick pushed up in Morph Ball (the Morph Ball layout's C-stick, as
  before), or a custom layout's Spring Ball control. Under FLICK alone the right stick's up is cut
  in Morph Ball, so the stick does not spring by itself.
- In VR the mode replaces the flat Spring Ball setting (`spring_ball`): NONE turns the Spring Ball
  off, the three others on (`PortVr::VrSpringBallEnabled`, in `SpringBallUnlocked`, also under the
  Archipelago rule). Off VR, or with the VR pad not on the first port, the flat setting decides as
  before. Echoes had none because the player's Quest Echoes settings have `spring_ball=0`.

Code: `platform/include/vr/vr_ball_jump.h` (modes, settings value, the flick detector; the same code
as Echoes', test `port_vr_ball_jump_tests`), `platform/vr/vr_pad.cpp`, `vr_settings`, the menu row
in `platform/include/vr/vr_menu.h` (shown at row 6, item 16 after PrimedGun's rows; checked in
`port_vr_menu_tests`, which still stops at its older calibration-page check), `vr_debug_tab.cpp`,
`CMorphBall.cpp`. The launchers' Controller tabs (PC and Quest) offer it too, after Beam wheel
lights the HUD beam box, and their Reset Controller resets it (key `vr_ball_jump` in
`launcher/core/launcher_keys.cpp`; `port_launcher_tests` checks its default and names against the
game's). The player confirmed it in the headset on 12-21 with these rates.

## 2026-12-21: boss fights from the debug menu, also on a save that beat them

Asked by the player: their save has beaten most bosses, so a boss room no longer starts its fight,
and testing a fight in the headset needed an old save. The VR menu's DEBUG > TELEPORT gets a BOSS
FIGHTS list (its last row; each fight's row says START): one click warps to the boss's room and
starts the fight there, on any save, with the player's own items. The console has the same as
`bossfight [n|key]` (no argument lists the fights and the one under way). Nine fights: Parasite
Queen, Hive Totem, Incinerator Drone, Flaahgra, Thardus, Omega Pirate, Meta Ridley, Metroid Prime
(its six exoskeleton rooms) and its essence.

A beaten boss stays beaten through two things the world state keeps: its room's script layers and
the mailbox's stored messages, which the room's objects get as it loads. For the visit, the fight's
rooms load with the new-game layers (the card's world defaults) and their load skips the mailbox
(`CStateManager::AreaLoaded`), while every other room stays the save's. Then the start lines of the
shader tour's boss steps run (`tools/quest_shader_tour.py`: a trigger's Entered fired, or Ridley's
relay's Zero), once the room is loaded, the player in it and the world running, after a settle of
1 s; the arrival gives up after 90 s, a step after 60 s.

The save comes back exactly as it was: when a fight's room unloads (`PrepareAreaUnload`), when the
player leaves for another world, and in every write of the game state (memory card, backup buffer,
save state: a scope at the top of `CGameState::PutTo`), the room's layers and the area's memory
relays (the world's SAVW relays of that area) are the save's. Nothing the fight switches in its
rooms is kept. A first version kept the fight's own layer changes (so a first win would count); the
Echoes Alpha Splinter test left the intro's "Boss Snatch Cinematic" layer on in the save after
leaving mid-fight, so the give-back is exact now. A new game state (a death's continue, a loaded
state, another file) ends the fight with nothing to give back (hook at the top of both `CGameState`
constructors). The session is keyed by world and MREA. The game-free part,
`platform/include/port_boss_fight_core.h`, is the same file as Echoes' (test
`port_boss_fight_tests`); the fights and hooks are in `platform/port_boss_fight.cpp`
(`CGameArea::VerifyTokenList` and `LoadScriptObjects`, `CStateManager`, `CGameState`); the menu in
`platform/include/vr/vr_menu.h` (`TeleportItem::Bosses`, `DebugPageKind::Bosses`;
`port_vr_menu_tests` checks them, but here it stops earlier, at its known calibration page
failure; Echoes' copy passes them).

Limits: a reward in the fight's room can be collected again (and shows again afterwards, since its
message goes back to the save's); what the fight changes outside its rooms stays (the player's
items, another room's layers switched by its scripts); a fight won on a save that had not beaten the
boss does not count. Some starts play their long intro: Meta Ridley's artifact cutscene, the
Parasite Queen's, the essence's fall. A save state taken mid-fight holds the save's layers with the
fight's objects.

PC, flat, a scratch copy of the exe with a copy of the player's Quest card (Samus A, 94 %): a plain
warp to the Sunchamber had no Flaahgra (layers 1001000); `bossfight flaahgra` loaded the new-game
layers, skipped the room's 7 stored messages and started the fight (intro, music, Flaahgra and
tentacles active); leaving for Tallon Overworld gave the save's layers back (0 messages changed) and
a plain warp back showed 1001000 and no Flaahgra. A state saved mid-fight and loaded had the save's
layers and ended the fight. The eight others started with every start object found; screenshots of
each intro. `ctest -L port`: the boss fight and console docs tests pass (4 failures known before:
launcher, settings index, arm IK, VR menu's calibration page). Unverified in the headset.

## 2026-12-21: the launchers compile the shaders by themselves

Asked by the player: a new install waited on the first logo (wait_for_shaders)
unless Compile Shaders was tapped first. Now both launchers start Compile
Shaders by themselves when they open with a playable game selected and the
record of the last compile does not match this install and these settings (the
record they kept already: on the Quest the APK's lastUpdateTime, MSAA,
multiview, foveation, per-pixel lighting and original experience; on PC
`shaders/compiled` in primedgun_launcher.ini: the exe's size and time, graphics
API, MSAA, VR, per-pixel lighting, original experience). Play waits for it as
for a tapped Compile Shaders; Stop (Quest) or Cancel (PC) ends it until the
launcher is opened again. One that ends well says nothing (the PC dialog closes
itself; the Quest line beside the button says the shaders are compiled); a
failure gets its message.

When: on the Quest when the panel resumes, when a disc copy or a transfer ends,
and when the game process is seen gone (a panel back in front while the game
was still exiting); on PC once the window shows and no other dialog is open
(looked at again every 500 ms), and when a disc is picked. Never over a running
game, a copy or a transfer, nor for an image the game's own check refuses.

A played start counts as a compile: `platform/include/port_shaders_ready.h`
writes `shaders-ready.txt` in the user folder the first time the startup
pipeline queue, seen non-empty, drains (ticked from `PortDebug::DrawUI`). The
launchers read it when the game ends and at their own start, record the shaders
as compiled for the current settings, and delete it; Play and Compile Shaders
delete an old one first. A start that quits before the drain, or one with lazy
pipelines (no startup queue), writes nothing. Test `port_shaders_ready_tests`.

PC, flat, each case in new scratch user and cache folders (MP_USER_PATH,
MP_CACHE_PATH): a marker at the launcher's start is recorded and deleted with
no compile; a selected disc and no record start the compile 1 s after the
launcher, recorded after 17 s (2542 pipelines); the game alone writes the marker
16 s after its start. Quest 3, the player's data, the new APK installed (and
installed again to make the record stale): a marker at the launcher's start
recorded, no compile; then the compile started by itself (4917 pipelines in
9.8 s), the launcher stayed, no message; reopened, no compile.
A game start on a scratch profile with its own empty cache wrote the marker
139 s after its start ("ready 4909").

`ctest -L port`: the same four failures (vr_menu, launcher, arm_ik,
settings_index). The player's settings and logs were unchanged. Unverified in
the headset by the player.

## 2026-12-21: the player's run with the eye-pass skip; list 9835 rows

The player played 46 minutes: the Meta Ridley fight in Artifact Temple (its
ending cutscene included), then Tallon Overworld, Chozo Ruins, Magmoor
Caverns, Phendrana Drifts, Phazon Mines and the Frigate. Start: 4837
pipelines ready 10.5 s after startup, 0 Dawn misses, nothing pruned. In play:
64 new pipelines, 46 of them in the Ridley fight (the tour's boss step covers
its start only), 8 Pit Tunnel, 6 Tower of Light, 4 Temple Lobby; 0 waits,
3893 skipped draws (3403 in the fight). Each differs from a list row in one to
six bytes: alphaUpdate on (2786), dstAlpha 255 where the list has none
(2764-2767), depthUpdate (2785), blend factors (2752, 2756), colour channel 0
lit or unlit (2420-2428), TEV stage bytes, or the vertex format.

List: the 9716-row list and the player's export (`build/usertest1221-export`),
9835 rows (82 new, 37 EyeClipImmediate twins); all 64 are in it; `check`
clean. The export went through the launcher (the APK is a release build:
`run-as` is refused).

Quest 3, the new APK, data kept: Compile Shaders 4917 pipelines (4837 before)
in 10.1 s, 0 failed. `ctest -L port`: the same four failures (vr_menu,
launcher, arm_ik, settings_index).

## 2026-12-20: VR eye passes skip a pipeline still building

A pipeline the startup compile did not have made the draw thread wait for its
compile in a multiview eye pass: the 60 to 140 ms hitches of the players'
runs (the MultiviewClip pipeline of each mono/eye pair). Mono passes and the
per-eye passes (EyeClipImmediate) already skipped such a draw. The wait came
from the 10-19 crash hunt, whose root cause turned out to be a multiview pass
with no draw at all (one "CP opcode error" each on the Adreno 740), which
`stereo_multiview_pass_draws` (encoding.cpp) replays per eye; a pass with some
draws skipped was never the fault.

- `command_processor.cpp`: an eye pipeline still building skips its draw, as
  the mono pass does; the object shows a few frames late the first time.
  `AURORA_MULTIVIEW_WAIT=1` waits as before.
- `encoding.cpp`: in a multiview frame's pass replayed per eye (no draw was
  ready), GX draws with an eye pipeline are not drawn: that pipeline is a
  multiview one, and one that became ready after the check would have been
  bound in a one-view pass.
- Quest launches over adb take `MP_PIPELINE_LAZY`, `MP_CACHE_PATH` and
  `AURORA_MULTIVIEW_WAIT` as string extras (PrimedGunVrActivity).

Quest 3 stress (scratchpad `stress_skip.py`): a scratch profile, lazy
pipelines and an empty scratch cache (every pipeline a cold compile on first
use), Vulkan multiview on, warps through 55 rooms of all 7 worlds in 13
minutes, the kernel log read after each. Skipping: 0 "CP opcode error",
0 device lost, 0 restarts, 0 waits, 40865 skipped draws. The same rooms with
`AURORA_MULTIVIEW_WAIT=1` (30 warps): 145 waits of the draw thread, 12.7 s in
all, up to 177 ms each, 2014 skipped draws (mono passes only). Two warps ended
on a prompt the presses did not close (Monitor Station, Save Station Mines C);
the next loaded. `ctest -L port`: the same four failures.

The player's run on 2026-12-21 (46 minutes: the Meta Ridley fight in
Artifact Temple, then all worlds): 0 waits, 3893 skipped draws (3403 in the
Ridley fight), no GPU error, clean exit; nothing looked wrong in the
headset. The 12-20 run had 10 waits (956 ms in all).

## 2026-12-20 (evening): the player's runs after the fixes; list 9716 rows

The player ran Compile Shaders (11 s) and played 15 minutes (Tallon
Overworld, Chozo Ruins, Phendrana Drifts, Phazon Mines). Start: 4807 pipelines
ready 9.3 s after startup, 0 Dawn misses, nothing pruned (9 misses before
`gpuCacheNoPrune`). In play: 30 new pipelines, 10 waits of the draw thread,
956 ms in all, none over 118 ms (the run before: 64, 27 waits, 3312 ms). None
is a sun-shadow row, outdoor Chozo rooms included. 12 are the Phazon Elite's
fight (Elite Research, GLOBAL context); the rest differ from list rows in one
field: colour channel 0 lit or unlit (bytes 2420-2428), the nativeVertices port
bit, or one TEV byte. Each came as a mono and a MultiviewClip pipeline, and the
wait was the MultiviewClip one: a multiview eye pass waits for a missing
pipeline (command_processor.cpp, from the 10-19 crash hunt), other draws skip.

List: the 9671-row list and the player's export
(`build/usertest1220d-export`), 9716 rows; all 30 are in it; `check` clean.

Rows derived from the code instead of play were looked at. A pipeline's config
is the draw's GX state: material data from the disc, but also the code's own
state and the moment's (lights, fog, model flags, visor, eye mode), so the
combinations the code allows far outnumber the ones drawn. Example: a lit/unlit
twin rule on colour channel 0 would add 6553 rows (+68%) and would have covered
6 of the 30. Echoes: +12868 rows (+66%) for 13 of its 16.

Quest 3, the new APK, data kept: Compile Shaders 4837 pipelines (4807 before)
in 15.5 s, 0 failed, 0 Dawn misses. `ctest -L port`: the same four failures
(vr_menu, launcher, arm_ik, settings_index).

Unverified in the headset by the player.

## 2026-12-20 (afternoon): sun-shadow rows in the list; Compile Shaders keeps the Dawn cache

The player ran Compile Shaders from both launchers (Prime 1 at 14:00 in 12 s,
Echoes at 15:07 in 13 s, both warm), then played Prime 1 twice (Tallon
Overworld; then Phendrana Drifts, Magmoor Caverns and the Phazon Mines) and
Echoes once.

**Starts.** Right after Compile Shaders: 4721 pipelines ready 10.7 s after
startup, 9 Dawn misses in the startup compile (Echoes: 4702 in 9.9 s, also 9).
The start after that: 4731 in 9.9 s, none. Compile Shaders had pruned them:
aurora's prune after the startup compile (`cache_prune`) deletes every Dawn row
the compile did not read, and a compile-only run reads none of the rows only
the game's own frames use (its presentation pipelines). A desk compile at 13:26
logged "Pruned 5 stale Dawn cache entries" after a startup compile without a
miss. Now `AuroraConfig::gpuCacheNoPrune`, set for `--compile-shaders`, skips
that prune (both games); the aged prune still caps the file. PC, scratch
folder: a second compile 4784 pipelines in 2.3 s, 0 misses, no prune.

**Play.** The first run: 10 new pipelines, 4 waits of the draw thread (293 ms).
The second: 64 new, 27 waits, 3312 ms, 49 of the new ones in Phendrana's Ruins
Entryway (18 waits, 2271 ms, frames of 1050 and 580 ms). Of the 41 that room
compiled for its own area, 37 are sun-shadow rows; the other 4 differ from
list rows in a colour channel only.

**Cause.** `ShaderConfig::shadow` (a draw that casts into the sun's shadow map)
and `shadowPass` (that map's own depth pipeline) come from the port's sun
shadows: setting `sun_shadows`, on by default, on retail models too.
`primedgun_seed.py` used `pipeline_seed.py`'s `remastered_reason`, which counts
the shadow bit as Remastered, and dropped shadow passes besides. So the list
never held one, a fresh install compiles them in every outdoor room, and a
player's own cache only had those of the rooms already played. The notes of
12-19 and 12-20 that call them "Remastered sun-shadow rows" were wrong.

**Fix.** `primedgun_seed.py` has its own `remastered_reason`, without the shadow
bit (pbr, sdf and the rest still go), and gives a shadow pass no eye rows: the
map is drawn once, from the sun. aurora's merge already took them (a shadow
pass keeps one sample). List from the 9002-row list and the player's export
(`build/usertest1220c-export`): 9671 rows. Added: 144 shadow colour rows in
each eye mode (mono, MultiviewClip, EyeClipImmediate), 168 shadow passes, and
23 other rows in each mode. A Quest 3 builds 6521 rows of it, 502 more (8%).
No tour or earlier export holds a shadow row this export lacks. The tour
records shadow pipelines only from where it stands; the player's walk through
Ruins Entryway found 37 more, so its coverage is partial. A shadow tour step is
still to do. A player with sun shadows off compiles these rows for nothing; the
merge does not leave them out yet.

**Crash in a Quest compile.** Checking the new list on the Quest, a Compile
Shaders run started as the headset woke aborted at 1154 / 4807: aurora's
`refresh_surface` got VK_ERROR_SURFACE_LOST_KHR and lost the device. The shell
had hidden the launcher's task and shown it again; Android destroyed the compile
window's surface, waited 2 s for its swapchain to go, and the next surface
refresh reconfigured the dead one. The compile loop draws no frame, so nothing
released it. It now calls `aurora_release_lost_surface()` each turn, as a main
thread waiting outside the frame loop must (both games).

Quest 3, the new APK, data kept: Compile Shaders 4807 pipelines (4721
before) in 11.5 s, 0 failed, 12 Dawn misses (the rest of the new rows; the
crashed run had built the others), no prune. Again with the headset put to
sleep 0.7 s in and woken 5 s later (scratchpad `compile_hide_check.py`): the
shell stopped the compile window twice, `release_lost_surface` let the surface
go and `surfaceDestroyed` returned 5 ms later (2 s before the fix); on waking a
new surface came up and the compile ended normally, 4807 in 12.7 s, 0 misses.

`primedgun_seed.py check` is clean. `ctest -L port`: the same four failures
(vr_menu, launcher, arm_ik, settings_index). Both APKs installed (data kept).
Unverified in the headset by the player.

## 2026-12-20: Compile Shaders runs behind the Quest launcher

The player pressed Compile Shaders and saw the game's ImGui progress bar in a
panel over the launcher, which it hid until the compile ended. They asked for
the progress in the launcher. Now:

- `CompileShadersActivity` opens over the launcher in its task, see-through
  (`Theme.PrimedGun.Compile`), takes no touch and no focus, and draws nothing:
  its SDL surface is one pixel, kept because SDL starts the game only once a
  surface exists. The compile needs the graphics device, not a picture.
- The game no longer draws its bar (`DrawShaderCompileProgress` is gone). On
  Android it writes its count to `shader-compile-progress.txt` in the user
  folder ("<built> <total>", written to a `.part` file and renamed, removed at
  the end) beside the result file it already left.
- The launcher, paused but in sight, reads that file every 250 ms while it is
  started. The Setup tab's status line under Stop says "Compiling shaders:
  <built> / <total>" and a bar under it shows the share. Stop still ends the
  compile; Play and the settings still wait for it. The Shaders row's line
  says the same, lower down.

Checked on the Quest 3 by pressing the button with `adb shell input tap`
(found with `uiautomator dump`): with the shaders already built, the line
read 226 / 4721 at the first screenshot and 2024 / 4721 three seconds later,
the bar under it filling; 4721 pipelines in 9.5 s, the count file gone at
the end, then the result dialog over the launcher; no FATAL in the log.
Echoes, the same day, also showed its count (its notes). A cold compile was
not timed again: the work is the same, only the window changed. The PC
launcher is unchanged (it reads the game's stdout).

A start from `--es primedgun_shader_cache compile` starts the compile from the
launcher's onCreate, before the launcher ever draws: the shell then shows the
task's old snapshot (the last run's panel) until the compile ends. Only the
scripted path does that; the button is pressed on a launcher already drawn.

Unverified in the headset by the player.

## 2026-12-20: the Quest launcher no longer downloads shader packs

Compile Shaders (2026-12-19, late) builds the whole list on any headset in
about two minutes. A pack saved that once per install, on a Quest 3 only, and
cost a capture on the headset for every release, a public manifest, and the
download, check and unpack code in the launcher. It matched only the exact
APK, the GPU driver and default settings (foveation off), and a Horizon OS
driver update made it useless without a word. The player asked whether the
download was still needed; it is gone:

- Removed: `ShaderPacks.kt`, `ShaderPackController.kt` and their test, the
  setup tab's switch, status line and progress bar, the questions before Play
  and Compile Shaders while a download ran, their strings, and XZ for Java.
- The setup tab's section is "Shaders" and holds Compile Shaders.
- `ShaderCacheTools.forgetPackDownload` deletes what the download left (its
  state file, an unfinished download, its preferences) when the launcher
  starts. No Prime 1 build had the download; of the tagged builds, Echoes
  v1.0.0-beta.4 has it.
- Kept: the game's import of `dawn_cache_import.db`, the launcher's scripted
  cache actions (export, clear, import, backup, restore, compile), and
  `tools/shader_pack.py` (capture, verify, pack, info) to measure what a pack
  saves. It no longer writes manifest entries; `--url` is gone.
- `iChris4/PrimedGun-ShaderCache`, the packs' repository, was deleted the same
  day. A launcher that still has the download (Echoes beta.4) finds no
  manifest and says there are no precompiled shaders for its version, as it
  did with the empty manifest; the game compiles its shaders itself.

## 2026-12-20: the player's run with the boss list

The APK with the 8948-row list (boss steps merged) on the Quest 3, about 20
minutes of play from Tallon Overworld through the Chozo Ruins, Phendrana Drifts
and the Phazon Mines. Warm start: 4683 pipelines ready 10.4 s after startup,
no Dawn miss in the startup compile (16452 hits). In play: 38 new pipelines,
101 Dawn misses and 19 waits of the draw thread, 1980 ms in all (none over 173
ms), plus one 332 ms frame. By the last resume snapshot before each: the Chozo
Ruins 14 waits (1423 ms; 7 of them, 700 ms, after the Hall of the Elders), the
Phazon Mining Tunnel 3 (384 ms) and the 332 ms frame, Phendrana's Observatory
Access 2 (173 ms).

**List.** The player's export merged: 9002 rows, every old row kept; 428
Remastered sun-shadow rows stay out, as the list holds retail rows only.
`primedgun_seed.py check` is clean. `ctest -L port`: the same four failures
as before (vr_menu, launcher, arm_ik, settings_index).

Echoes' Aurora now resets a colour channel half no stage reads (its
`docs/PRIMEDGUN.md`, 2026-12-20). Prime 1's copy of Aurora does not have that
change.

## 2026-12-20: boss fights in the shader tour

The tour left every boss asleep (`NOT_WOKEN`): woken and killed, a boss runs its death script,
which changes the world for the steps after it. The player's run of 12-19 showed what that
costs: 186 pipelines compiled in the final fight and after it. `tools/quest_shader_tour.py` now
has ten `boss:<name>` steps (`--only boss`), each on a new game, after its world's death step:
the fight's start fired, every phase and attack in turn (attacks picked by where the player
stands), the death, its cutscenes and the item after; the game starts again after each. Metroid
Prime is two steps (the exoskeleton through Subchambers One to Four, the essence from Subchamber
Five), and the ending (its cutscene, the credits) a third. The Incinerator Drone, script objects
only, has its own; the other minibosses (Sheegoth, Beetle, Elite Pirate, Chozo Ghost, Drone) are
the kills steps'.

On the Quest 3 (all ten pass): Parasite Queen 87 s (210 pipelines), Meta Ridley 168 s (261),
Hive Totem 74 s (176), Incinerator Drone 91 s (187), Flaahgra 136 s (198), Thardus 206 s (443),
Omega Pirate 172 s (531), exoskeleton 210 s (467), essence 196 s (676), ending 50 s (161): 23
minutes. Merged, they add 114 rows: the list is 8948. All ten keep credit in the record's cover
(the essence 202 pipelines no other step draws, Thardus 70, the Omega Pirate 41); the record
says 264 of 1534 steps add pipelines, 80 of 324 minutes.

Of the 186 rows the player's fights compiled, the steps draw 88 (86 in the essence's lair, 2 at
Thardus). Of the 98 others, 86 are shaders the steps draw, but blended or written otherwise
(blend factors, dstAlpha, depth and alpha writes: fades, the essence's ghost in the visors it
does not show in), and 12 shaders the steps never draw; 6 are the Landing Site after the
ending. The list keeps all 186 from the player's export; the gap matters for a list rebuilt from
tours alone.

Hits come from the console: `kill` (a part's health), `send <part> Damage` (the boss reads it as
a shot's), and the new `shoot <id>|target [charged|missile|super] [dist]`, a real projectile
for the bosses that react to one (a charged shot or missile in Meta Ridley's throat, the
Essence's Phazon hits). `objs`/`obj` name a boss's parts by joint (`owner=u<n> joint=<name>`,
`CCollisionActorManager::PortJointName`), and the console now runs on Windows (Winsock), so the
steps were developed on the flat PC build.

Meta Ridley's last stage failed on the Quest at first (240 s, no second stun): his throat counts
only while his breath opens it, and his breastplate only in the first frames of the flinch the
throat's hit causes (`CRidley::Flinch` opens it, the animation's next damage event shuts it).
The step waited for `obj` to report each state, and each reply over adb took a few frames. The
new `waitstate <id> <state>[,...] [frames] [fresh]` ends on the tick an AI state is entered, and
the console runs lines a client sends together with no reply in between, so the step sends the
whole stun at once (`Console.batch`): a new breath, the throat, the flinch, the breastplate.
Both stuns then land on his first breaths, on the PC (161 s) and on the Quest (168 s).

Found on the way:

- **Exoskeleton.** Firing Subchamber One's start trigger by hand gave it a second Start, which
  stayed pending: after its retreat it left before the player's fall and stopped in room 1. The
  script's own trigger is enough; each retreat's cutscene starts the next room's jump-in.
- **Subchamber Five** is a shaft: a player warped there falls into the lair, which unloads Five,
  before its trigger fires. `BOSS_ARRIVE` fires it with the warp.
- **The ending.** `settle()` presses a button first, which after the ending's warp skips to the
  credits, where the world no longer ticks: `warp(..., settle=False)`, and `follow(leaves=True)`
  ends the cutscenes when the world stops.

Open: teleported with `room` from Subchamber Four to Five, Five's cutscene crashed the PC build
at the lair's hand-over (a null current camera in `CSamusFaceReflection::Update`); the step
starts in Five instead, so the real walk from Four is untested. Not covered: the better endings
(a new game qualifies for neither) and the Phazon Suit's pickup after the Omega Pirate.

## 2026-12-19 (late): Compile Shaders in the launchers; one Vulkan pipeline cache on desktops

The player's run with the 8557-row list fought the final bosses: 186 retail
pipelines compiled in play, 180 of them in the final fight (Metroid Prime's
lair 156, Subchamber One 14) and 6 at the Landing Site after the ending; 91
waits, 8.9 s in all, the worst frame 650 ms. Their export puts them in the
list: 8834 rows. The tour leaves bosses asleep (`NOT_WOKEN`); its boss steps
are the next entry.

**Compile Shaders.** `metroid_prime_port --compile-shaders` (or
`MP_COMPILE_SHADERS=1`) runs the startup compile of the list and ends: no
disc, no window (`AuroraConfig::startHidden`), no log file, lazy pipelines off.
It prints its progress for the PC launcher (`compile-shaders: start <total>`,
`progress <built> <total>`, `done <built> <seconds> <hits> <misses>`) and
writes the last line to `<user folder>/shader-compile-result.txt` for the
Quest launcher; on Android it draws the progress in its panel.

The device has to be the one a headset start creates: Dawn's cache key holds
the adapter, the device's enabled features and its toggles (`DeviceBase`'s
cache key), and on the Quest fragment density maps flag every pipeline. A
headset start enables the eye sharing features (AHardwareBuffer and sync fd on
the Quest, D3D12 resource and DXGI fence on Windows) and multiview. So with
the headset on in the settings, `PortVr::OpenXRPrepareAuroraForShaderCompile`
applies the headset start's backend and device options without a runtime
(Direct3D 12 for Auto on Windows, `xrInterop`, fragment density maps when
foveation is on), and the run compiles the eye rows too.

- PC launcher (`launcher/ui/shader_compile_dialog.cpp`): Compile Shaders on
  the Setup tab runs it in a dialog (progress, time left, Cancel, the output in
  `<user folder>/shader_compile.log`). The line under it says whether the
  shaders are compiled for this exe and the settings that change them
  (graphics API, MSAA, headset, per-pixel lighting, Original experience;
  `primedgun_launcher.ini`, `shaders/compiled`).
- Quest launcher: Compile Shaders in the Precompiled Shaders section starts
  `CompileShadersActivity`, a 2D panel in the `:game` process (Play and the
  settings wait for it, Stop cancels it), and says how it went when it ends.
  `--es primedgun_shader_cache compile` presses it from adb.

Measured. Quest 3, caches cleared: the panel built 4197 pipelines in 126.5 s.
A headset start's cold compile took 76 s on 12-16: a 2D panel gets lower
clocks than an immersive app. The headset start after it, on the player's
settings: 4197 pipelines ready in 9.6 s, 14935 Dawn hits, 4 misses, no hold.
PC (RTX 5080): Vulkan with the headset on enables the same features as the
player's 11-24 VR start through VirtualDesktopXR; a flat start after the
compile found 15237 hits and 5 misses.

**Desktop Vulkan: one VkPipelineCache.** Dawn's Vulkan default is a
VkPipelineCache per pipeline, serialised into the blob cache after its
compile. NVIDIA's driver serialises about 650 KB for each: the 4182 startup
pipelines made a 2.7 GB `dawn_cache.db`, took 57 s to build and write, and 19
to 29 s to read back at every start (a warm start's shader hold waited 27 s).
aurora now enables `vulkan_monolithic_pipeline_cache` on desktop Vulkan: one
cache for the device, which Dawn stores only when the embedder calls
`dawn::native::PerformIdleTasks`, and aurora never does. The compiled
pipelines are left to the driver's own disk cache. With NVIDIA's cache moved
to an empty folder (`__GL_SHADER_DISK_CACHE_PATH`, honoured for Vulkan on
Windows): first build 16.8 s, next start 2.0 s; `dawn_cache.db` 17.6 MB (the
shader modules), NVIDIA's cache 36 MB; the game's memory after its startup
compile 1216 MB private instead of 1522. Android keeps the per-pipeline caches:
the Quest's packs are those entries. Untimed: AMD's, Intel's and Mesa's
drivers, which keep disk caches of their own.

Open: a PC VR start after a compile is untested (no runtime on the desk). The
Quest packs are captured with default settings, foveation off: a player with
foveation on has other pipeline keys, and the pack does not help them.

## 2026-12-19 (night): konst selections no stage reads stop keying pipelines

The player's two runs with the 10463-row list (Phazon Suit: Phendrana Drifts,
then Magmoor Caverns and Phazon Mines): 57 pipelines compiled in play, 15 waits
for 1.5 s in all, the worst frames 354 ms (Ice Ruins East) and 262 ms (Ruined
Courtyard). Two are Remastered's sun-shadow pipelines, which the list leaves
out. Of the 55 retail ones, 23 differ from a list row only by the konst
selection (kcSel, kaSel) of a stage that reads no KONST input.

**Cause.** GXSetTevKColorSel and GXSetTevKAlphaSel stay as the last material
that used them left them, and aurora keyed them whether or not the stage reads
them, so one shader took a new key for each kind of material drawn before it.
No tour can cover that: it depends on draw order. 1987 of the list's 10463 rows
were such duplicates, and the reset would also have turned 8 of 52 and 7 of 39
retail misses of the player's two earlier runs that day into hits.

**Fix.** `pipeline_unused_inputs` (aurora, shader_info.cpp) resets a stage's
kcSel when none of its colour inputs is KONST, and its kaSel when none of its
alpha inputs is. It runs on every draw and on every cached row aurora loads, so
older caches and seeds fold the same way and the layout epoch stays. The seed
tool resets them too (`normalised`), and `check` refuses a row that keeps one.
Echoes' aurora already takes konst selections from uniforms.

**Matching without an export.** aurora's key is xxh3-64 of the config, seeded
with the shader type, and a Quest row is stored as drawn (MSAA 1, no HUD
sample), so a player's logged keys can be matched against the list's rows and
one-field changes of them before the launcher's export is at hand: 38 of the 57
here.

**List.** Rebuilt from the 10463-row list and the player's export: 8557 rows
(34 MiB, was 41). Every old row is kept once reset, and every retail pipeline of
the player's three runs that day is in. The run's other 32 retail pipelines were
real variants of list rows (depth or alpha writes off, lighting on or off, a clip
plane, the dst alpha setting) or draws the list did not have, in Phendrana's ruins,
Research Lab Hydra and Shore Tunnel.

**Quest 3.** Warm start with the new APK: 4425 pipelines ready in 9.0 s, no
Dawn miss (5629 in 9.6 s with the 10463-row list); the first start built the 8
binaries the headset lacked, in 10.1 s. Two `suits` steps on the desk (Exterior
Docking Hangar, Air Lock) drew 201 and 338 pipelines and stored 2 new rows,
neither with a konst selection set. Not yet checked in a player's run.

## 2026-12-19 (evening): grapples in the shader tour

The player's run with the 9940-row list: 43 pipelines compiled in play, 14
waits for 1.45 s in all, the worst frame 315 ms in Frigate Crash Site. Four are
Remastered's sun-shadow pipelines, which the list leaves out. Of the 39 retail
ones:

- **16 come from the grapple beam**, which no tour step used. A probe in Frigate
  Crash Site drew them: a grapple draws 10 in every suit (12 in the Power Suit),
  and the Wave, Ice and Plasma Beams add 4. The grapple arm fades in and out,
  in a hard-clipped and a faded half, beside the cannon of the selected beam.
  The thermal and X-ray visors add none.
- **8 are eye versions of mono-only rows** (the Frigate's escape cutscenes,
  Reactor Core). The list had those draws only as mono rows, from the
  player's earlier exports recorded with the cinematic screen on; with the
  screen off the same draws are eye passes.
- 15 others: 6 more in Frigate Crash Site that no probe drew again, 9 one-offs.

**Console.** `grappleat <id> [dist]`: stands the player dist units (8) from a
grapple point, eye level with it, holds L and A, and two updates later locks
the point as the orbit target. In VR the hands and the head pick grapple points
(VrLookToLockTarget keeps the screen pick out), so with the controllers on a
desk an L press locks nothing.

**Tour.** New `grapple:<world>:<room>` steps in the 17 rooms whose grapple
points are on a layer a new game has on (`shader_tour_enemies.grapple_rooms`).
Each point is swung on with each beam in the combat visor, then with the Power
Beam in the thermal and X-ray visors, firing a charged and a tapped shot during
the swing.

**Seed tool.** A mono row with no eye row beside it gets both eye rows
(MultiviewClip and EyeClipImmediate): with the cinematic screen off, the same
draw is an eye pass.

**Run.** `--all --only grapple`: 17 steps in 13 minutes, none failed. They drew
all 16 grapple pipelines of the player's run, 14 of them in Frigate Crash Site.
The record's cover is computed over the measures in the run's folder only, so
it was rebuilt from the 12-19 tour's `uses.jsonl` and this run's: 252 of 1524
steps add pipelines, 58 of 301 minutes. 10 of the 17 grapple steps stay in the
cover (12 minutes).

**List.** From the 9940-row list, the player's export and the run's two
exports: 10463 rows (mono 3502, MultiviewClip 3459, MultiviewFull 43,
EyeClipImmediate 3459), 41 MiB, every old row kept. All 39 retail pipelines of
the player's run are in. The eye-row rule adds 264 rows; the run adds 177 that
the player's export does not have. `ctest -L port`: `port_console_docs` wanted
`grappleat` in docs/CONSOLE.md; the other failures are the same four as before
(vr_menu, launcher, arm_ik, settings_index). The APK on the Quest 3: 5629
pipelines ready in 11.2 s with 142 Dawn misses (rows this headset had never
compiled), then 9.6 s with none.

## 2026-12-19: the player's run after the targeted tour

The APK with the 9767-row list on the Quest 3 (5322 pipelines ready in 9.3 s,
no Dawn miss at startup), a short play in the Phazon Suit: the quick panel,
Magmoor Caverns' Fiery Shores, the Frigate's Reactor Core Entrance. 56
pipelines compiled in play (64 on 12-18) and 107 Dawn misses (317): two
frames over 250 ms (288 and 356 ms) and about 15 waits of 60 to 165 ms. No
single cause: draws the list has, in another state (alpha writes or depth
writes left on, culling, a lighting channel, a vertex format), and four with
the cannon's clip plane. Four more are Remastered's sun-shadow pipelines (the
player has Remastered shadows on); the list holds retail rows only, so they
stay out.

**List.** From the 9767-row list and the player's export: 9940 rows (mono
3422, MultiviewClip 3238, MultiviewFull 42, EyeClipImmediate 3238), every old
row kept, 52 of the 56 in (the other four are the shadow rows). `ctest -L
port`: the same four failures as before (vr_menu, launcher, arm_ik,
settings_index). The APK on the Quest 3: 6702 rows merged, 5378 pipelines
ready in 9.0 s, no Dawn miss.

## 2026-12-19: targeted shader tour (Prime 1)

Could a debug room replace the tour? Measured on the tour's record: of the 4248
list rows it attributes to a step, 66% come from each room's own geometry
(1848) and from cutscenes (944), which only exist in their rooms; enemies give
720 (17%), the suits, hands, beams and pause screens 733 (17%). So a test room
cannot. The tour was slow for another reason: only 47 of its 278 minutes of
steps added pipelines (shots 77 min for 17 rooms that add something, the left
hand 60 for 13, the suits 42 for 24), and kills went to all 275 rooms.

**Enemy index.** `tools/shader_tour_enemies.py` reads the disc's script
layers: 73 creature kinds (object type, ANCS and character) in 152 rooms; 44
rooms hold them all. Two kinds sit only on layers a new game keeps off (an
Elite Pirate in Elite Research, layer 1; a Metaree in Ruined Gallery, layer 2).

**Tour.** Kills and burns run only in those 44 rooms and in the rooms whose
recorded kill step killed something: 57 kill and 42 burn steps (550 with
`--everywhere`). A room's off layer is switched on for its steps and off again
after. An enemy listed inactive, waiting for its trigger, gets `send Activate`
and 30 frames; one still inactive is left, and the log names both cases.
Sleeping bosses are not woken. A room may kill as many kinds as the cover
expects there, at least 4. `--rooms-of <kinds>` keeps the rooms where the
record says such steps ever added pipelines (`--all --only suits --rooms-of
suits,lefthand,shots`: 48 rooms); `--plan` prints the steps and exits.
`Steps.finish(planned)` (both repos; Echoes plans everything) drops the
record's rows of steps the tour no longer plans, so a room whose kill step
killed nothing leaves the plan at the next run (9 steps after this run).

**Run.** `--all --only pause,kills,burns`, seeded with the 12-18 measures: 116
steps in 21 minutes, 115 passed. 66 kinds killed, 14 never met before (two
Elite Pirates, the Metaree, three War Wasps, a Chozo Ghost, an Ice Sheegoth, a
Beetle, a Drone, a Puffer, a Space Pirate, Thardus's rock and a rock). Not
killed this time: Flaahgra (asleep) and two of Quarantine Cave's rocks (the
cap). Record: 246 of 1507 steps add pipelines, 51 of 290 minutes.

**Crash: the Omega Pirate.** Elite Quarters' kill step closed the game twice:
SIGSEGV in `CAnimationManager::GetAnimationTree` from `CBSFall::Start` under
`COmegaPirate::Think`. The console's `kill` damaged the boss's body, so
`ApplyLocalDamage` ran `CPatterned::Death`, whose knock-down asks for a Fall
animation of severity One, and the Omega Pirate has none (index -1). In the
game its body passes damage through: the boss copies its heart's health each
tick and dies by `KillOmegaPirate`. `kill` now damages the heart's collision
actor (`COmegaPirate::PortHeartId`, TARGET_PC), and its beam knockback follows
`CStateManager::ApplyDamage`: none where the beam is deflected or would not
hurt the body (a Triclops without its bomb, the Elite and Omega Pirates). The
step then passed: a woken Space Pirate, a healing nodule, the grenade launcher
and the Omega Pirate, 294 pipelines. The 12-16 kill had not crashed, likely
because the boss's body state then ignored the knock-down.

**List.** New `assets/primedgun_pipeline_cache.db` from the PC cache, the
exports of the four tours (12-16 rooms, 12-16b, 12-18, 12-19) and the player's
12-18 export: 9767 rows (was 9399): mono 3362, MultiviewClip 3183,
MultiviewFull 39, EyeClipImmediate 3183; 38.5 MiB. All 128 hashes the player's
two 12-18 logs called new are in it (64 of them were not in the 12-18 list),
the five Pit Tunnel ones included, which the tour still does not draw.
`primedgun_seed.py check` passes; `ctest -L port` fails the same 4 tests as on
12-18 (vr_menu, launcher, arm_ik, settings_index). The APK with it on the Quest
3, warm: 5322 pipelines ready in 8.0 s (5007 in 8.5 s on 12-18), no Dawn miss.

## 2026-12-18 (evening): the player's second run, compressed shader packs

From the player's short Prime 1 run on the Quest 3 the evening of 2026-12-18
(the APK with the 12-18 list, pack installed): 4421 rows queued, 5007 ready in
8.8 s, 0 Dawn misses at startup; then 61 waits for 6.4 s in all, over 100
distinct new hashes, none of them in the seed.

**Pause screen: the inventory's 3D Samus.** 46 of the 100, and a 981 ms
stall, came with the first pause (Chozo Ruins): variants of known suit
materials, additive and with depth writes on or off. They are the doll's item
pulses (`CInventoryScreen::UpdateSamusDollPulses`, `CSamusDoll::Draw`), drawn
only while a category is entered with A and an item is selected; the tour's
pause only looked at the pages. `PAUSE` in `tools/quest_shader_tour.py` now
enters each of the five categories and steps through its items. On the
headset (Triclops Pit, Phazon Suit) that pause drew 46 of the 46.

**Kills with a beam.** The console's `kill <id> [damage] [beam]` now runs the
enemy's knockback as that beam's shot does after the damage
(`CPatterned::KnockBack`, direct, from the player's side), so its follow-up is
drawn: alive, plasma sets it on fire, wave shocks it, ice freezes it; dead,
plasma burns a medium creature to ash (`BurnDeath`, the dissolve through the
ashy texture), power and wave explode it. The follow-up comes from
`CKnockBackMgr`'s table, by beam and creature size: plasma blows a small
creature up (Puffer, Triclops, alive or dead) and only sets a large one on
fire. The knockback runs even when the enemy deflects the beam now, as the
damage does: a Triclops takes beams only while it holds a bomb. `obj` prints
the enemy's size. The tour's `kills` step now hits with wave, then plasma
(half a point each), then power; a new `burns` step burns the room's
medium-sized kinds to ash, once per kind and run.

**Not reproduced: Pit Tunnel.** Five waits, 395 ms (the 357 ms stall in
Magmoor's Pit Tunnel), are alpha-tested materials (GEQUAL 64) drawn as a
depth-only pass (blend ZERO/ONE), an additive pass and an opaque pass, all
MultiviewClip, with their mono twins made at the same time. None of the tours
drew any of them in any mode. Ruled out at the desk: the Triclops' plasma
death (its knockback now runs; it explodes), the pause screen standing and in
the Morph Ball in that room (Phazon Suit), and the burn to ash (a Triclops is
small). The model is still to be found.

**The rest.** Sun-shadow variants (ShaderConfig byte 2 bit 4) in Impact Crater
and Phendrana, eye-mode twins (byte 13) and clip-plane variants (byte 10)
of rows the list holds in another form: a list built from the tour cannot
foresee them all, the pack and the local cache take them after one sighting.

**Compressed shader packs.** A pack's rows are already zstd per entry (Dawn's
cache), so a pack barely compresses with a small window, but whole-file xz
finds the repeats between pipelines: the dev-build packs go from 65.0 to
29.5 MiB (Prime 1) and 91.1 to 39.2 MiB (Echoes) at xz -9 (12 s to pack,
1.3 s to unpack on the PC; zstd -19 gives 43.3 / 59.1). `tools/shader_pack.py`
writes `<pack>.db.xz` beside the pack, and its manifest entry gains
`"compression": "xz"`, `unpacked_size` and `unpacked_sha256` (`size` and
`sha256` are the download's); `info` and `verify` read either. The launcher
(`ShaderPacks.kt`) downloads `<cache>/dawn_cache_import.db.part.xz`, checks
it, streams it through XZ for Java (`org.tukaani:xz` 1.10, 0BSD) into the
`.part` file with a 100 MiB memory limit (xz -9 needs about 65), checks the
unpacked size and SHA-256, then renames it; an entry with any other
compression is skipped, so an older launcher and a newer manifest never
mistake a compressed file for a pack. The real 38 MiB xz -9 file (the
player's whole cache, 95 MiB) unpacked in 2.9 s in a unit-test JVM on the PC
with a 512 MiB heap, the Quest's `dalvik.vm.heapsize`; not yet timed on the
headset. Unit tests:
`ShaderPacksTest` (selection of compressed entries, bad unpacked fields, an
xz round trip). `docs/RELEASING.md` and the ShaderCache README describe the
`.db.xz` assets.

## 2026-12-18: console presses in VR, the pause screen's vertices, warm starts, more tour steps

From the 2026-12-17 headset test of the APKs with the new lists (the 2026-12-16
entry below) and its logs.

**Console presses never reached the game in VR.** With OpenXR running,
`PortVr::VrPadUpdate` writes port 0's virtual pad every frame from the
controllers, after `PortConsoleFrame`, and the console's `press`/`stick` went
through that same virtual pad. A Quest on a desk reports hand tracking
(`/interaction_profiles/khr/simple_controller`) as connected controllers, so
each console press was replaced in the frame it was made: in the tours of
2026-12-16 the ball, bombs, boost, power bomb, shots, charges, missiles, the
pause screen and the map never happened (the beams and pause steps drew nothing
new; visors, warps, `give` and kills are console commands and did). Now the
console keeps what it holds (`PortConsoleHeldPad`) and the VR pad adds it to its
own: buttons together, a stick the console moves wins, trigger travel the
larger. PrimedGun Echoes had the same fault (`PortInput::HeldPad`). Quest 3:
`press x` forms the ball and leaves it, `press start` opens the pause screen.

**The pause screen lost the Samus doll in Landing Site.** At the test, after a
door was opened in Landing Site (Phazon Suit), the pause screen's 3D Samus was
almost all missing; the log had "Frame staging full: 6535 draws skipped
(vertices 5119 of 5120 KB)" for 20 frames and more. On Android with room
geometry off, `frameBuffersDeferred` holds the frame limits at scale 1 until
room geometry asks for them (upstream 56b186aa6, #217), which put the vertices
back at 5 MiB and undid `MinVertexBufferSize` (10 MiB, the 2026-10-07 entry).
The held vertex limit is now `max(VertexBufferSize, MinVertexBufferSize)`
(`frame.cpp`), and a frame that still outgrows a held limit takes the scaled
limits from the next frame on (`reserve_frame_bytes` calls
`aurora_reserve_frame_buffers`, logged once: "frame vertex data outgrew its
held-back limit"). Quest 3, at the desk through the console: Landing Site,
Phazon Suit, a door opened, the pause screen: the doll whole, no "staging full".

**A warm start says "Loading shaders" and does not hold.** The test logs showed
the hold at every start: a warm Quest 3 builds its list of about 4,200
pipelines in 7-10 s, from cached binaries, and the hold's threshold is 5 s.
`port_shader_hold.h` now also reads Dawn's cache lookups
(`aurora_get_dawn_cache_lookups`, `gpu_cache.cpp`, both forks): at least 16
lookups and no more than one miss in 20 make a warm start, which holds only
past 20 s (`Release::Cached`; log "shader hold: not needed (cached binaries,
loading in the background, N pipelines queued)"). The toast then reads
LOADING SHADERS (overlay: "Loading shaders"), without the skip line; COMPILING
SHADERS stays for a compile. Quest 3: hold not needed (3594 queued), 4357
pipelines ready in 7.8 s, 12615 Dawn hits and no miss; the headset showed
"LOADING SHADERS 2395 / 4188" over the Dolby logo.

**More tour steps** (`tools/quest_shader_tour.py`):

- `suits:<world>:<room>`: the Power, Varia and Phazon Suits in the room, a shot
  and the ball in each. Samus wears the best suit she holds
  (`CPlayerState::InitializePowerUp`), so a suit is put on by giving it and
  taking the better ones. The test's Phazon Suit came from the player's save:
  the tour gave items up to the Gravity Suit only.
- `lefthand:<world>:<room>`: the four suits with the cannon in the left hand,
  through the new console command `vrset <key> <value>` (any `vr_*` setting,
  applied as the headset menu applies it). The test's second burst of new
  pipelines followed `vr_use_right_hand 1->0`.
- `shots:<world>:<room>`: every beam (a shot, a charge, a missile) at the
  room's nearest door, else into the room. From 3.5 m: on a desk the untracked
  hand leaves the cannon aiming low and to the right of the view, and from 7 m
  the shots hit the frame. The step's detail says whether the door opened.
- `pause:<suit>:<hand>`, eight steps in the first world: the pause screen's
  three pages (L, R) and the map in each suit and hand. They replace
  `beams:<world>`.

A test of the first room (Exterior Docking Hangar) on the Quest's cache: the
Phazon Suit's pause screen drew 132 pipelines the other suits' did not, the
suits step 184 and the left hand 60 more; the Quest's own cache took 46 new
rows in those twelve steps. The steps run with every visit, which is measured
again (its ball, bombs and power bomb are presses); the cutscenes and the kills
keep their 2026-12-16 measures.

Results (Quest 3, 2026-12-18, `--all --only frontend,pause,visit,suits,lefthand,shots`,
the 2026-12-16 measures of the other steps kept in `uses.jsonl`): 1109 steps in
3 h 59, none failed. The doors: 131 opened, 137 stayed shut (doors locked by
their room's script, the Frigate's above all, and shots that met the frame), 7
rooms without one; the impacts are drawn either way. The record keeps 253 of
1691 measured steps: 47 of 280 minutes. Pipelines no cheaper step draws: room
visits 1767 (93 of 275; 1390 before, without the ball's presses), cutscenes 944,
kills 720, the left hand 287 (13 rooms), the suits 258 (24), the shots 141
(17), boots 81, the pause screens 36 (the Phazon Suit's, left-handed), beams 8,
the front end and a death 3 each. So a room's lights seldom make new
pipelines: the shots step adds some in 17 rooms. The Quest's own cache went
from 5953 to 6665 rows. New `assets/primedgun_pipeline_cache.db` from the PC
cache and the exports of the three tours: 9399 rows (was 8125): mono 3232,
MultiviewClip 3066, MultiviewFull 35, EyeClipImmediate 3066; 37.1 MiB. The APK
with it on the Quest 3, warm: 5007 pipelines ready in 8.5 s (4357 in 7.8 s with
the 2026-12-16 list), no hold, no Dawn miss; the process at the title 888 MiB
against 839 MiB, about 70 KB per added pipeline.

## 2026-12-16: shader tour: cutscenes, measured steps, fast reruns

The shader tour (2026-12-15 entry below) left the cutscenes out, so a first
play still compiled their shaders, and every rerun took the whole tour. Both
fixed, the same way in PrimedGun Echoes.

**Cutscenes.** `tools/shader_tour_cutscenes.py` reads every room's script
(SCLY) from the disc image (`--disc` or `MP_DISC`) and lists what starts each
cinematic camera: the relay, trigger or timer state whose connections
activate it, with the script layers it needs, or the camera itself when
nothing in the room starts it (`direct`). 289 starts in 108 rooms, 17 of
them direct; 286 are in rooms of the tour's room table. A cutscene step turns
on the layers the game has off (`layers <mrea>` reads the live state: an
earlier cutscene may have switched one off), reloads the room (`warp`), then
`fire <id> <state>` (the object sends that state's connections, active or
not) or `send <id> Activate`, with `cinespeed 4`: `CMFGame` scales the
tick's dt while a `CCinematicCamera` is current, and cutscenes are not
skipped meanwhile. The step ends 1 s after the last cinematic camera, after
10 s of play that draws nothing new, or after 60 s. The tour's settings play
cutscenes immersive, so their eye rows are recorded.

Traps met on the way: seamless pickups (on for the tour) patch the item
cutscenes' relays out of a room at load, so `fire` says "no such object";
the step reloads the room with `seamlesspickups 0`, and turns it on again
before firing so the item's message goes to the HUD. A map station's message
box takes no console press: the step ends ("stopped on a message") and the
game starts again for the next. A cutscene can take the game to another world
(the Frigate's end, the Artifact Temple's way to the Impact Crater): `layers`
then says "no such area in this world", and the next step warps back first.

**Measured steps.** `aurora_pipeline_use_tap` (`pipeline_cache.cpp`, console
`pipeuse start|take|stop`) records the hash of every pipeline a draw looks
up, whatever its context; the tour takes it at the end of each step
(`uses.jsonl` in its output folder). `tools/shader_tour_steps.py` (the same
file in both repos) then picks greedily the steps that draw pipelines no
cheaper step does (boot steps first, then the most new pipelines per second)
and writes `tools/shader_tour_yield.tsv`: step, new, used, seconds, detail,
stamped with the list's layout (`GXPipelineConfigVersion.PortGxLayoutEpoch.
schema`, 16.4.1). Without `--all` a tour runs only the steps the record
keeps and those it does not list (rooms or cutscenes added since); a layout
change, or `--all`, runs everything and writes the record again. A step that
failed twice in one output folder is left alone.

Results (Quest 3, 2026-12-16, `--all`): 852 steps in 1 h 43, 5 failed;
`--resume` passed 3 of them. Left out: Missile Station Mines' visit (standing
in the station the game stops ticking, as in the first tour) and Subchamber
Five's cutscene `000A000F`, which crashed the game (SIGSEGV, a null current
camera in `CCameraManager::GetCurrentCameraTransform`). Subchamber Three's
direct camera `00080035` crashed once the same way (`CSamusFaceReflection::
Update`) and played on the retry. Both are Metroid Prime's subchambers with a
cutscene started out of its order; not seen in play, not investigated.

The record keeps 207 of 857 measured steps: 33 of 99 minutes. Pipelines no
cheaper step draws: room visits 1390 (87 of 274 visits), cutscenes 1049
(58 of 285), kills 803 (55 of 275), world boots 64, front end 3; the beams,
pause and death steps draw nothing the others do not. The Quest's own cache
went from 5122 to 5726 rows. New `assets/primedgun_pipeline_cache.db` from
the PC cache and the exports of both tours: 8125 rows (was 7137): mono 2805,
MultiviewClip 2644, MultiviewFull 32, EyeClipImmediate 2644; 32.8 MiB.

## 2026-12-15: precompiled shaders: compile hold, Quest shader packs

Goal: no shader stutter and no compile wait at a first play, above all on the
Quest 3, where a draw whose eye shader is not built waits for it (skipping it
faults the Adreno 740) and a cold start compiles the whole list from source.
Three parts, the same in PrimedGun Echoes.

**Compile hold** (`platform/include/port_shader_hold.h`, tested by
`port_shader_hold_tests`). At the first logo (`CSplashScreen`, before the
resume prompt) the boot probes the compile for one second; when the queue
would take more than about 5 s at the measured rate, it holds on the logo with
the "Compiling shaders" count and "Press A or Start to play now" (the
headset's toast says PRESS A TO PLAY NOW). It lets go when the queue is
empty, on A/Start, after 30 s without progress, while the D3D11 front-end hold
pauses background builds, or when the setting is off: `wait_for_shaders`
(Video > Quality, default on; `MP_SHADER_HOLD=0|1` for one run). A warm start
never stops. Log: `port: shader hold: ...`.

**Pack import** (`extern/aurora/lib/webgpu/gpu_cache.cpp`, byte-identical in
both forks). A `dawn_cache_import.db` in the cache folder, of the current
`CACHE_SCHEMA`, is merged into `dawn_cache.db` at startup (`INSERT OR IGNORE`,
rows stamped with this launch so the prune keeps them) and deleted, good or
bad. Aurora now logs Dawn hits and misses at the end of the startup compile
and at shutdown: the number a pack is judged by.

**Quest launcher.** `ShaderPacks.kt` reads `manifest.json` of
`iChris4/PrimedGun-ShaderCache` and picks the pack of this game, version code
and GPU identity (`LauncherNative.gpuIdentity()`: a Vulkan probe in the
launcher library, FNV-1a of vendor, device, driver version,
pipelineCacheUUID, device and driver names; dlopen, no new link).
`ShaderPackController.kt` downloads it on resume (release assets of that
repository only, size and SHA-256 checked through
`ReleaseUpdates.downloadVerified`), into the cache folder as the import file.
Setup tab: a "Precompiled Shaders" switch (default on), status, progress, Skip
/ Download / Retry; Play during a download asks Play Now or Wait. No pack, no
network or a custom GPU driver: silent, the hold covers it. Scripted actions
on the launcher (`--es primedgun_shader_cache export|clear|import|backup|restore`,
`ShaderCacheTools.kt`) work on the release APK, refuse while the game runs,
and write `shader-cache-result.txt`; Game Options > Export Shader Cache gives
testers the same export. `tools/shader_pack.py` (same file in both repos)
packs a cache, captures a pack on the connected Quest on a scratch profile
with the player's caches backed up and put back, and verifies one.

PC checks (RTX 5080, Vulkan, scratch `MP_USER_PATH`, flat): cold, 8 threads,
605 pipelines ready in 5.2 s, hold not needed; cold with
`MP_PIPELINE_THREADS=1`, hold 5.1 s then "compile done"; with a pack made from
that run's cache, 1764 entries imported, 1957 hits / 0 misses, ready in 1.6 s,
no hold, import file gone. Kotlin: `ShaderPacksTest` (selection, URL trust,
bad manifests) passes. Not checked yet: the hold screen and A in the headset,
the download row in the panel (a pack on the Quest 3: see the results below).

**Shader tour** (`tools/quest_shader_tour.py`, run on the Quest 3 on
2026-12-16). On the Quest, scratch profile, console over `adb forward`: one
start per world (`MP_BOOT_WORLD`), `warp` to each of the 275 rooms of the AP
room table; in each room items, four facings, every visor (thermal and X-ray
redraw the room's own geometry and creatures), the ball with bombs, boost and
a power bomb, and the room's enemies frozen then killed, each kind (class and
model) once per run (`goto`, `freeze`, `kill`; only enemies of the player's
area, since a neighbouring loaded area does not tick). Every beam (shot,
charge, missile) only in the first room of each world: lights and fog are
uniforms, not pipeline keys, so the arm cannon and its shots draw with the
same pipelines in every room. Once per world, at its last room, damage and
death; the front end, pause screen and map once. It exports the app's caches
before and after (the player keeps the added rows); `primedgun_seed.py build`
then takes the PC cache and the export. Resumable (`done.txt`, `kills.txt`).
Not covered: enemy attacks, boss fights, cutscenes, scanning, pickups; the
caches saved by play (PC VR rows are twinned) fill part of that.

Results (Quest 3, 2026-12-16, about 1 h 40 in all): 274 of 275 rooms. Each
start boots the world's first room, sets `seamlesspickups 1`, then warps:
booted straight into Ruined Fountain the game sat on a pickup message for
good. Missile Station Mines is left out: standing in the station, the game
stops ticking and A does not resume it. Kills include Flaahgra, a Metroid and
both Metroid Prime stages. The player's own
Quest cache was beta.2's (GX version 15): nothing usable. New
`assets/primedgun_pipeline_cache.db` from the PC cache and the tour's export:
7137 rows (was 3173): mono 2515, MultiviewClip 2300, MultiviewFull 22,
EyeClipImmediate 2300. On the Quest 3 that list is 3414 pipelines: a cold
start (caches cleared, headset awake) had them ready after 75.7 s, the hold
letting go at 74.0 s on "compile done"; warm, 3469 pipelines in 5.4 s (10409
Dawn hits, 0 misses). Two earlier cold runs took 229 and 233 s with the
headset asleep on the desk: the system throttles a sleeping headset, so only
awake timings count. A launcher action right after the game ends, or while the
headset sleeps, times out in the shell ("Timeout while requesting window
placement"); `launcher_action` force-stops the launcher, wakes the headset,
waits 5 s after a game and relaunches every 15 s until the activity is up. The
guardian's dialog does the same to a headset on a desk, outside its boundary
(seen in logcat as `GuardianDialogActivity`), and most likely also stalled an
Echoes capture's game at GPU init for its whole 900 s: `shader_pack.py` now
pauses the guardian for its run (`debug.oculus.guardian_pause`, the player's
value put back), as the tour does.

Pack (2.0.0-beta.11 dev build, versionCode 16, Adreno 740, GPU identity
e3a6c1b189640743): `shader_pack.py capture` wrote 8280 Dawn entries (56.3 MiB
of blobs, a 65.0 MiB file). `verify` on cleared caches: 8280 imported, 3414
pipelines ready in 4.6 s, 10145 Dawn hits / 0 misses, no hold (warm start).
Cold against pack: 75.7 s against 4.6 s. Not published: a pack is only valid
for the exact APK released (`docs/RELEASING.md`).

## 2026-12-09: roll-independent shoulder yaw history

Supersedes the fused-forward/right estimator: the right axis leaked roll into
body heading. Shoulder yaw now uses only gaze and the tracking frame's yaw.
Hold yaw near vertical with hysteresis, then unwrap the returning horizontal
projection against the prior heading so a pitch crossing is not a 180-degree
body turn. Virtual stick/snap turns rotate the held heading with the tracking
frame. Physical yaw is intentionally held near the vertical singularity;
headset roll is not an input. Hand orientation and calibration stay unchanged.

Validation: repeated pitch crossings to +/-179 degrees and back at five
headings, normal physical yaw, virtual snaps while looking vertically, and
tracking-loss continuity. A 1,500-frame in-game synthetic sweep crossed both
verticals repeatedly; all sampled headings stayed aligned with the expected
body direction (dot 1.0). User headset confirmation remains necessary.

## 2026-12-09: saved alignment defaults and vertical-pitch continuity

Defaults now match the user's saved calibration: off-hand X/Y/Z = -30/-25/+90 mm,
pitch/yaw/roll = 0/180/0 degrees, shoulder height = +35 mm relative to the headset.
Existing profiles retain their saved values; RESET CONFIG uses these defaults.

Shoulder heading fuses the headset's horizontal forward axis with the forward
axis inferred from its right vector. Projecting gaze alone reverses past
90-degree pitch; using both axes avoids that flip. Complete inversion has an
ambiguous heading, so retain the previous stable heading there and during
tracking loss. Genuine yaw/snap turns still update while looking down.

Regression sweeps pitch and roll through +/-179 degrees at five headings,
plus yaw changes past vertical and inversion continuity. Camera and controller
poses are unchanged; this only affects the estimated shoulder frame.

## 2026-12-09: wrist stretch sleeve and shoulder height

Power/Varia/Gravity/Phazon use separate native hand and forearm sections.
Connect the existing wrist rim vertices so the original bone weights stretch
the new faces across wrist rotation. Power's closed forearm cap is opened first
(17 triangles removed), avoiding a connector layered over a closed surface;
its small wrist pinhole is also closed. Fusion's wrist is already continuous.
Material, vertex, normal, UV and CSKR arrays stay unchanged. Fingerprint checks
still exclude replacement models. Geometry remains generated from the user's disc.

Shoulder height defaults to 130 mm below the headset (100 mm higher). CONFIG
has SHOULDER UP/DOWN in 1 mm steps, also exposed in F1 > VR and saved as
vr_offhand_shoulder_up. Increasing the value raises the target independently
of hand calibration. RESET CONFIG restores -130 mm.

Validation: connector fixture verifies triangles join both original skin
sections; all eight original assets pass. All meshes remain closed through 56
skinned wrist poses, without non-manifold edges. A 1,000-frame OpenXR render
run loaded the wrist connector and exited cleanly; wrist target error stayed
below 0.0001 game units. Physical comfort/alignment still needs player testing.

## 2026-12-09: native off-hand elbow closure and shoulder IK

Added fingerprint-guarded elbow caps for all eight original grapple-arm suit
meshes. Only closed boundary loops behind native Y=0.22 are filled; wrist and
finger seams remain open. Reuses original rim corners, vertex/normal/UV arrays
and CSKR weights. Unsupported/replacement models pass through unchanged.
Power adds 13 triangles across two openings; Varia/Gravity/Phazon add 17 each;
Fusion variants add 11 each. Runtime generates the patch from the user's disc.

Off-hand posing now solves shoulder/elbow/wrist from an estimated shoulder
230 mm to the non-weapon side, 60 mm back and 230 mm below the head, aligned
to the headset's horizontal facing (including physical head yaw). The pole points down/out; controller rotation drives the wrist,
not the elbow's bend plane. The hand stays authoritative on over-reach by
extending the upper arm visually; no collisions or gameplay logic change.
The cached arm still uses its matching simulation camera for stable locomotion.

Validation: synthetic open-sleeve cap fixture, malformed/replacement rejection,
IK reach/close/cross-body/mirrored targets, all eight retail mesh fingerprints,
unchanged material/vertex/normal/UV data and preserved wrist boundary topology.
Real-disc synthetic controller render sampled four hand positions/rotations;
posed wrist error stayed below 0.0001 game units, shoulder error zero. Actual
headset appearance and shoulder estimate need player testing.

## 2026-12-09: off-hand alignment controls

CONFIG now exposes controller-local left/right, forward/back and up/down in
1 mm steps, plus model pitch/yaw/roll in 1 degree steps. F1 > VR has the same
six values. Settings persist through the regular VR settings path and reset
with RESET CONFIG. The fixed additional 170 mm setback is removed; default
position is again (-30, -25, -90) mm, with rotation (0, 180, 0) degrees.
Positive forward/back moves along the controller's forward axis, negative back.
User calibration is saved per profile; release defaults remain source defaults.

## 2026-12-09: experimental native tracked off-hand arm

Opt-in `vr_offhand_arm`: VR menu CONFIG > OFF-HAND ARM (EXPERIMENTAL), or
F1 > VR > Camera > Tracked off-hand arm. Uses the built-in grapple-arm ANCS
and its current suit character, independently of gameplay's grapple arm.
Off-hand grip pose follows the same roomscale tracking origin as the cannon.
Grip curls the middle/ring/little fingers; trigger curls the index; available
thumb touch/button input poses the thumb. Controller bindings are unchanged.
Tracking loss, morphing, cinematics and active grappling hide the visual arm;
the original grapple animation remains responsible for grappling. Left-handed
play selects the other controller and mirrors the native arm.

PrimoidVR's off-hand coordinate conversion and SamusHand input-to-finger code
are reused with credit to Nishirasu (RCPrevidi); see NOTICE for source revision.
The native FP skeleton has different bind axes and three joints per finger, so
its curl axes are derived from its own bones rather than copying body axes.
This is a first implementation: wrist alignment, curl direction and all suits
need headset testing. No collision, climbing, grabbing or damage changes.

## 2026-11-24: VR menu CROSSHAIR switch

The user asked for a way to turn the aiming crosshair off in the headset (Echoes first; both
games have it). New VR setting `vr_crosshair` (default on): VR menu CONFIG > CROSSHAIR (page 3,
after FLOATING HUD) and the F1 VR tab's Camera section. `PortVr::VrHideCrosshair()` (headset
running and the switch off) makes `CCompoundTargetReticle::DrawOrbitZoneGroup` and Trilogy's
`PortTriDrawCrosshairs`/`PortTriDrawAiming` draw nothing; the lock-on, scan and grapple reticles
stay, and the desktop always draws it. The game's own crosshair opacity is left alone. Not in the
launchers. `port_vr_menu` covers the row, its toggle and the reset.

## 2026-11-24: merged upstream port c872da704 (0.46.0)

The upstream repository is gone: github.com/Odrannnn/MetroidPrimePort and the
Odrannnn account answer 404 since mid-November, so `git fetch upstream` fails.
Its last commits survive in forks that kept the history:
gaudizer/metroidprimeport's `build-v0.46.0` branch is upstream 0.46.0
(`c872da704`, 2026-11-12) plus one CI commit of the fork's own, and
tib-kpl/MetroidPrimePort and gitlodey/MetroidPrimePort-h700 contain the same
commit. It descends from the last upstream commit fetched here (`d2c4acbc6`,
2026-11-08), so the content is upstream's, unchanged. No fork holds a later
upstream commit, and Software Heritage's last visit (2026-10-30) is older. The
local `refs/remotes/upstream/port` was set to `c872da704` by hand.

60 upstream commits since the 0.42 base Nobbie merged on 2026-11-07: releases
0.43.0 to 0.46.0, Steam Input gyro and back buttons (Linux), the pad used last
takes player 1, the quick save-state slot kept between launches, Precise stick
deadzones, resolution scale up to 8x, crosshair colour over enemies the beam
hurts, per-frame vertex array copies made once, paletted textures keeping their
other palettes, map pickup dots, Remastered exposure and water fixes, strings
from a translatable STRG, and the shared UTF-8 path helpers.

Conflicts (9 files), all kept from both sides:
- aurora.cpp: upstream's `aurora_joystick_update_ns` next to the fork's tagged
  `aurora_end_frame*`.
- command_processor.cpp/.hpp: upstream's per-frame array copies
  (`frame_array_range`, `clear_frame_arrays`) after the fork's de-index plan and
  bind-group cache. Resident arrays still come first; the copies are cleared
  when the frame's recording ends, so stereo replay and pipelining read ranges
  of their own frame.
- input.cpp includes; debug_ui.cpp (crosshair target colour, `sHideHelmet` stays
  on by default); controls.cpp (the OpenXR dead-zone note, then Precise stick
  deadzones); settings.cpp (`quick_resume_prompt_enabled` plus upstream's
  `state_slot`; the fork's temporary-file write kept, through PortUtf8);
  port_debug.h (FrameWorkStats, then the fork's vsync comment); and
  tests/port_map_side.cpp (the fork's symlink skip, through PortUtf8).

Build fixes: `gx::shutdown` lost upstream's reset of the single empty texture
bind group (the fork's array of two is reset below it), and the launcher card
import (main.cpp) and the fork's GCI import code (port_gci.cpp) use
`PortUtf8::FromUtf8`/`ToUtf8` in place of the removed `PortGci::PathString` /
`PathFromString`.

Input (49e271151): any pad used, virtual included, now takes pad port 0. In
Gamepad mode the "OpenXR Controllers" virtual pad takes it back as soon as the
VR controllers move, and a real pad takes it when it is used. PrimedGun mode's
VR pad is merged into port 0 whichever pad holds it.

Checks: build/vr, `ctest -L port` 207/207 (port_entity_schema_current skipped:
no clang-19 here), desktop Landing Site boot. Not checked: the headset, the
Quest APK.

## 2026-11-23: functional HUD placement controls from Echoes

Ported Echoes' completed HUD-offset rendering changes (Dawid Brüning's
5d7a3407b, 3d333b2f2, 40457c11d, 38e1e821c and subsequent cleanup/range fixes).
Prime 1 already exposed the saved calibration keys but never applied them.
The head-locked perspective route now receives an off-axis shift; the 2D HUD
plane and its per-eye framebuffer-copy rectangle carry the corresponding
position offset. Keep the whole-vector clip shift: component-wise edits shear
rather than translate the HUD. World, weapon and visor-effect routes are not
assigned the HUD calibration offset.

Desktop, Quest launcher and VR Calibration offer HUD vertical/horizontal
placement over -2..2 in 0.05 steps, with the existing size/distance controls.
The launcher now marks these keys active. Defaults remain zero and existing
reset/synchronization paths use the same keys. Added stereo regressions for
both-eye movement, unchanged depth, zero-offset compatibility, plane scaling
and uncropped scan-window copies.

## 2026-11-21: beam-switch resource loading

Start loading the selected beam and its auxiliary resources during the outgoing
FromBeam animation, and keep updating that incoming beam before the wipe begins.
ChangeWeapon reuses the prepared beam instead of calling Load again (which would
release its partially prepared suit-arm model).

CGunWeapon's loading update now explicitly touches the normal gun/arm textures,
as well as the current visor model. The normal-model readiness check must not
rely on a render pass that may be skipped or may touch only Thermal/X-ray models.
The existing resource-readiness gate is retained: no timeout forces an unloaded
beam into use. A wait exceeding one second logs gun/aux readiness and resource
queue counts, followed by the wait duration when it completes.

This addresses loading paths that can prolong the hologram phase. The reported
5–15 second stall has not been reproduced on the affected player's machine;
remaining stalls should be investigated using the new beam-switch diagnostics.

## 2026-11-20: recover pinned Dawn downloads (issue #19)

The old Dawn source/release host is unavailable. Source downloads now recover the
same commit through google/dawn, with the original SHA-256 unchanged. This is a
location change, not a graphics dependency upgrade. Automatic provider selection
uses an explicitly supplied package, an installed Dawn, or verified source;
explicit package builds without a URL fail with recovery instructions.

Windows x64 CI builds the existing PrimedGun-patched Dawn package, preserving the
OpenXR Vulkan hooks. macOS and Windows ARM64 CI build the pinned source directly.
Quest, Linux and Vision Pro package scripts use the recovered source URL and
retain their existing patches/checksums. No unavailable release assets are
silently replaced with an unpatched Windows x64 VR library.

Build-WindowsDawn.ps1 accepts -DxilPath for SDKs that omit dxil.dll, using that
same file in Dawn's copy target and the package. Windows CI checks other installed
SDKs before starting the expensive build. Fresh hosted CI and macOS builds still
need validation after these local changes are pushed.

## VR: Apple Vision Pro (2026-11-08)

visionOS port, from Wiicompiled VR's (docs/VISIONOS.md). The game cross-compiles with Ninja as
MetroidPrimeGame.framework; a SwiftUI app (visionos/) links it, imports and checks the disc,
and runs the game's aurora_main on its own thread once the immersive space exists. OpenXR comes
from platform/vr/visionos, an OpenXR provider on CompositorServices and ARKit linked in place of
the loader; openxr_metal.mm is the graphics backend; Aurora's lib/webgpu/metal_interop.cpp copies
the eyes into IOSurfaces ordered by MTLSharedEvents.

- CMake sets no IOS for CMAKE_SYSTEM_NAME=visionOS, but SDL defines SDL_PLATFORM_IOS there, so
  main.cpp's iPhone paths apply as they are. The build switch is MP_VISIONOS, the code's
  MP_PLATFORM_VISIONOS or TARGET_OS_VISION.
- aurora::main is not linked there: its SDL main would start SDL's UIKit app, and SwiftUI owns
  the process. SDL runs on the offscreen video driver; Dawn gets a detached CAMetalLayer.
- nod builds for aarch64-apple-visionos(-sim), a tier-3 Rust target, with nightly -Zbuild-std
  (AuroraNodProvider.cmake). Corrosion's check that the target is installed is skipped by not
  resolving rustup toolchains.
- PS VR2 Sense controllers (xr_visionos_accessories.mm): GameController buttons, ARKit accessory
  poses in an ARKit session of their own (re-running the compositor's session would restart
  world tracking), answering the Touch profile. Aurora leaves them out of SDL's gamepads, which
  would otherwise read every button a second time.
- Checked in the visionOS simulator: NKit disc mounted, session FOCUSED, title screen on the
  virtual screen, clean quit back to the launcher.
- First headset run crashed at Play in Dawn's MetalPixelFormat (DAWN_UNREACHABLE): the Metal
  backend enables TextureCompressionBC on the iOS family (`supportsBCTextureCompression`, iOS 16.4+)
  but maps BC to MTLPixelFormat only under DAWN_PLATFORM_IS(MACOS). The simulator reports no BC.
  tools/Build-VisionOSDawn.sh widens both guards (UtilsMetal.mm, TextureMTL.mm) to the iOS family.
  The prebuilt ios-arm64 package likely has the same fault on BC-capable iPhones.
- port_log_file.cpp forked its copier; fork() fails on the iOS family, so the log held its header
  only. There the copier is a thread (a crash can lose what is still in the pipe).
- After both fixes: on the headset the session reaches FOCUSED, 1920x1824 eyes, about 90 fps on the
  title screen, DualSense Edge seen by SDL, clean quit. Unchecked: gameplay in stereo, the Sense
  controllers, comfort.

## VR: leave the four original barrel wings untouched (2026-11-07)

Nozzle wing bones 19..22 are excluded from mirroring, cutting, welding and bone
remapping. BOTH original sides are emitted as authored. Keep their exact vertex
and normal float bits during deduplication/output rather than rounding or
normalizing them. These parts were already complete: only the body and other
incomplete components need reconstruction. All 176 original wing triangles
(44 per wing) match the disc's positions, normals, UVs, weights and material
assignments exactly in an independent local comparison. The optional retail
fixture regression also compares every original wing position by bone.

## VR: preserve opening panels and stereo beam-change wipe (2026-11-07)

Do NOT average paired bones at the cannon mirror seam. Nozzle corners intentionally
cross X=0; clipping those moving pieces and welding them ties the opening flaps
together and retains slivers of the bad-side component. Mirror whole good-side
hinged components by bone ownership, with their original single-bone weights;
discard their entire opposite-side counterparts. Only fixed/centre pieces and
rigid suit arms are clipped/welded. Updated cannon: 2,140 triangles, 2,072 vertices,
70 fixed-body seam vertices; every vertex retains a single original bone influence.

In immersive VR use the complementary solid/hologram clip-plane transition for
original visuals too. The legacy screen-copy/clip-cube wipe is view-dependent.
During InWipeDone keep the last LOCAL wipe distance, following the tracked gun's
current pose rather than leaving the plane fixed in world space.

IMPORTANT stereo uniform rule: a GX view-space clip plane must follow each eye's
position transform with its inverse transpose (including eye translation and
head-locked scales). StereoUniformLayout carries the optional clip-plane byte
offset captured by fill_uniform. Copying the mono equation unchanged clips the
eyes differently. Uniform sizes, shader configuration and eye projections do
not change. Regression checks compare signed distances for both eyes under
rotation, translation and nonuniform head-locked scale.

## VR: rigid suit-arm half-mirror and beta.8 (2026-11-07)

The forearm behind the cannon is a rigid CMDL attached to the cannon's animated
elbow locator; it has no independent CSKR. Extend the canonical-resource mirror
conversion to Power, Varia, Gravity, Phazon and all four Fusion arm variants.
Retain the good -X half, clip crossing faces, replace +X with its reflected copy,
and share centreline vertices. Original suit material/texture bytes and elbow
attachment are unchanged. Geometry fingerprints leave replacement arms alone.

IMPORTANT: retail arms use signed-short normals and VAT1 display-list commands.
The rebuilt normals are float: clear CMDL's short-normal bit AND use VAT0 in the
generated lists. Changing only the array stride or flag reads float bytes as
shorts and corrupts lighting. Expanded symmetric model/surface bounds must cover
the mirrored half. Cache arms independently and clear them with mods reload.

Windows launcher/game and Quest source version are 2.0.0-beta.8; Quest versionCode
is 13. Windows build and 28 focused regressions pass. Local independent checks
verify all eight arms' mirrored winding/normals, shared seams, material bytes,
bounds and VAT0 layout; all source arm resources match PAL and USA Rev2 exactly.
Headset visuals and animation still require player testing. No beta.8 APK built
or release published as part of this change.

## VR: original cannon full half-mirror (2026-11-07)

Supersedes the experimental 199-triangle draw-time underside patch. The entire
incomplete +X half of retail CMDL 19AE626C is replaced by the good -X half.
Triangles crossing X=0 are clipped with interpolated normals, UVs and skin
weights. Reflected faces reverse winding; matching left/right bones (nozzle,
g2..g11, base and panel pairs) are remapped in a rebuilt CSKR 7281CDBA. No bones
or animation IDs change. Centreline positions/normals are welded independently
of UVs and share symmetric weights, so the halves stay joined during animation.
Internal faces lying wholly on the mirror plane are discarded.

All five original beams share the mesh and retain byte-identical material sets.
The generated model has 2,228 triangles, 2,148 skinned vertices and 124 shared
centreline vertices. A local independent verifier checks mirrored winding,
normals and bone weights, valid indices and the shared seam under an asymmetric
synthetic pose. This does not replace a live animation/headset test.

CResLoader builds a coherent mesh/skin pair from the user's currently selected
disc/mod resources when VR is enabled. All three original mesh/skin/skeleton
fingerprints must match, so replacements remain untouched. Mods reload clears
the pair; either load order is tested. No game geometry is bundled or written
back to the disc. The separate hologram model is unchanged.

IMPORTANT for future merges: this is a bind-pose mesh and CSKR conversion, not
a render-matrix reflection. Preserve paired-bone remapping, shared seam weights,
both resource interception paths and cache reset. It needs no changes to VR eye
matrices, stereo flags or left-hand culling. Windows build and 27 focused checks
pass; charge, fire, beam switching and left-handed play still need headset testing.

## VR: upstream 0.42 local testing merge (2026-11-07)

Merged 254 Prime 1 upstream commits from d57a819a2 through 34b66b083
(native port 0.42.0) onto 2428c6eb7 on codex/testing-upstream-20261107.
This is a local Windows test merge; do not push without user approval.
Product version remains beta.7.

PipelineConfig remains 2788 bytes: this VR fork already carried upstream's
polygon-offset floats. ShaderConfig retains the 16-byte header, including VR
flags in byte 13; upstream colorMatrix shares byte 11 with actorDecal.
Cache layout epoch 4 invalidates old GX rows after the uniform/key changes.
The 3173-row VR seed retains its exact config bytes and stereo/native/map
flags and twins, with only its cache epoch updated.
Upstream's fog, alpha-reference and texgen matrix state now live in uniforms;
retain eye uniform reconstruction and explicit screen-projection matrix slots.

Particle VISQ queries are mono custom draws. In immersive VR they return full
visibility until there is a stereo query implementation, so they cannot fade
an effect visible to a turned headset based on the simulation camera alone.
Desktop queries retain upstream behavior. MorphCameraPosition must return
false in immersive VR, including the unmorph failsafe path. Keep tracked gun
transforms, left-hand mirroring, cannon lock-on, wrist visor selection, spring
ball default, the PrimedGun updater, resume prompt, per-eye fog/depth copies,
HMD water culling and the confirmed retail X-ray UV orientation/blur toggle.

## VR: visor effects follow the head (2026-11-04)

User report: water drops, splashes and similar effects on Samus's visor did not
follow where the headset looked, and looked distorted or vanished. They are
CHUDBillboardEffect generators (WaterSheets on leaving water, VisorRainSplashes,
VisorGoo, FrostExplosion, projectile and electric hits on the visor), drawn
0.01 units past the first-person near plane (0.2). Nobbie's billboard change
placed them ahead of a CPU head pose (VrHeadViewTransform: upright, no roll) and
drew them as world geometry, so: they lagged the eyes' own pose, ignored head
roll, a few millimetres of head movement pushed them behind the near plane, and
at some 14 cm from the eyes their disparity (~25 degrees) cannot be fused. The
refracting (TIND) drops were also culled by the body camera's near plane once
the head turned more than ~18 degrees.

Now the effect stays in the game camera's space as on the TV, the generator is
marked (CParticleGen::PortSetVisor) and the renderer's sorted list, or
CHUDBillboardEffect::Render, draws it between PortVr::VrBeginVisorDraw and
VrEndVisorDraw on the new aurora route AURORA_STEREO_ROUTE_VISOR (12): head-locked
like the HUD but without its scales, the eye offset scaled by
aurora_set_stereo_visor (0.21 / (20 units x vr_metroid_hud_distance), so the
effects read at the HUD's distance while their depth stays in front of the
world). Inside a visor draw VrParticlesFaceHead() is false, so
VrParticleBillboard and the ORNT/VFX paths keep the TV's camera-facing quads.
Spawns spread over the eyes' field of view (VrEyeTangents) instead of the game
camera's 4:3 frame. VisorGoo's 45-degree view check uses the head, as the rain
splash rate already did. Regression: port_vr_stereo "visor draw" cases. Desk
run (PSVR2, Landing Site rain): "visor 1" draw per immersive frame, no errors.
The user confirmed in the headset that it works.

## VR: PC VR on Vulkan (2026-11-04)

The first step towards Linux VR: the Vulkan path has to work on the desktop.
F1 > Video > Graphics API = Vulkan now starts VR on Vulkan instead of refusing
it ("OpenXR requires the D3D12 graphics backend"); Auto and D3D12 keep D3D12.
It is the Quest's direct presentation, unchanged: the runtime creates Dawn's
VkInstance and VkDevice (XR_KHR_vulkan_enable2, Vulkan 1.2 and timeline
semaphores when offered), the session is bound to Dawn's queue, the eyes are
drawn into the runtime's swapchain images, and Dawn's device lock guards the
runtime's four queue-touching calls. Pipelined pacing comes with it.

- `vr/openxr_windows.h`: `OpenXRWindowsBackend` holds the D3D12 backend or
  `OpenXRVulkanDirectBackend`, chosen in `OpenXRPrepareAurora` from the
  configured backend. The direct backend and its header now build on Windows
  too; the AHardwareBuffer bridge and `OpenXRQuestVulkanBackend` stay
  Android-only. `OpenXRVulkanGraphicsRequirements` moved to
  `vr/openxr_vulkan_requirements.h`.
- Aurora's `vulkan_direct_interop.cpp` builds its real bridge on Windows when
  the port hands it Vulkan headers (`AURORA_VULKAN_DIRECT_HEADERS`, pinned
  Vulkan-Headers v1.4.335 fetched by the root CMakeLists). There the patched
  entry points are looked up in `webgpu_dawn.dll` at run time, so a build with
  the stock Dawn still starts: Vulkan VR then logs "direct presentation needs
  PrimedGun's patched Dawn" and the game continues flat on Vulkan.
- `tools/Build-WindowsDawn.ps1` builds that Dawn: aurora's pinned revision,
  `quest/dawn/apply.py`, MSVC and DXC as encounter/dawn's release workflow
  builds dawn-windows-amd64, packed in the stock layout under `build/wd`.
  Configure with `-DAURORA_DAWN_PACKAGE_URL=<path>` (a plain path; CMake turns
  a `file:///C:/` URL into `/C:/` and fails) and `-DAURORA_DAWN_PACKAGE_SHA256`.
  The GitHub archive holds Dawn's submodules as empty directories, which
  `fetch_dawn_dependencies.py` runs git inside: the extraction must create
  them (`quest/Build-QuestDawn.ps1` skips directories, which only works on a
  work directory whose dependencies were fetched before).
- Multiview stays off on the desktop (only Android requests the feature): one
  pass per eye, as on D3D12.

Desk test (PSVR2 through SteamVR on the desk, RTX 3090, scale 0.75 = 2550x2601
eyes, 120 Hz, pipelined, Landing Site, own `MP_USER_PATH`): Vulkan 120 layers/s,
no skipped slot after the first two seconds, render 7.4 ms, no failed
submission over 90 s, clean quit (STOPPING, IDLE, EXITING); D3D12 with the
patched DLL 120 layers/s, render 7.1 ms. Port tests 196/196 (one skipped).

The user's headset session the same day (PSVR2, 120 Hz, 7 minutes through an
elevator and a world change): 49824 frames in 416.3 s (119.7 FPS), the VR menu
layer up, the render scale raised live from 0.75 to 1.00 in five steps (each
pausing the pipeline for the pair rebuild), a clean quit; the user said Vulkan
works. Headset removal was not tried.

The launcher's Port Config tab now has Graphics API (the `graphics_backend`
key: Auto, Direct3D 12, Vulkan, Direct3D 11 and OpenGL, the last two marked as
starting without the headset). The game takes a change made while it runs
(`ApplyChangedSetting`) for the next start instead of writing its own API back
at the next save; `port_launcher_tests` checks the launcher's names against
`PortGraphicsBackend::Choices`.

## VR: retail X-ray orientation and blur correction (2026-11-01)

The user confirmed depth in the first test but reported its image upside down
and asked to retain the blur. Use the retail four-tap blur and its authored
framebuffer UV orientation. Immersive VR still uses the full viewport and an
undistorted base-image mapping (scale 1 instead of retail's 0.9); each blur tap
samples its own eye's palette output. Do not replace this with a conventional
quad whose V direction is inverted. Headset confirmation remains required.

## VR: retail X-ray depth-cue test change (2026-11-01)

Retail X-ray uses an I8 framebuffer copy, C8 palette conversion and a four-tap
radially stretched composite. Immersive VR now keeps the full viewport and
composites the palette result once at unchanged UVs, preserving binocular
features instead of smearing them. Desktop and virtual-screen effects retain
the retail distortion. Keep the per-eye intensity copies and palette outputs;
regression: RetailXrayPaletteKeepsSeparateEyeImages. This verifies routing,
not the reported depth perception: confirmation in-headset is still needed.

## VR: upstream 0.37 beta.7 local testing merge (2026-11-01)

Merged 142 Prime 1 upstream commits through Odrannnn/MetroidPrimePort `port`
at `d57a819a2` onto released beta.6 (`5d4095622`), on the local branch
`codex/testing-upstream-beta7-20261101`. Do not promote this branch until
headset testing is complete. The product version is beta.7; Quest versionCode
is 12, following beta.6's 11.

Preserve the separate eye depth copies, full-eye retail fog composites,
HMD water visibility/near caps, tracked weather, and VR shader header extension.
Upstream's new PBR shader-key flags use the remaining bits of byte 10; the VR
bits stay in byte 13, with attributes at byte 16 and pipeline version 16.
The shader output-declaration patch must retain material-specific coverage
expressions when adding volumetric fog. Phazon shell remains disabled in
immersive VR while respecting upstream's new toggle for desktop play.
Adaptive simulation's current-state presentation is retained, without letting
the flat-screen frame limiter disable normal headset interpolation.

Windows now uses upstream Dawn v20261029.114630 (118436b3f8f6).
The Quest source pin and verified archive hash follow the same revision;
keep PrimedGun's multiview, OpenXR device, and fragment-density-map patches.
Test fog, water, visors, Remastered frozen effects, menus, lock-on movement,
morph transitions and cinema direction in-headset before pushing.

## VR: the Teleport block in the VR menu's DEBUG tab (2026-10-31)

The user asked for the F1 overlay's Teleport block (Cheats page) in the headset,
in both games. DEBUG now has pages: its switches and readouts, then TELEPORT
(PREVIOUS AREA, NEXT AREA, PREVIOUS WORLD, NEXT WORLD, RELOAD ROOM, and WORLDS
and ROOMS, which open lists on the pages after it, twelve to a page, at the page
holding where the player is, marked HERE). The overlay's combos and their filter
become these lists: the headset has no keyboard. Prime 1's overlay has no
previous/next buttons (PrimedGun Echoes' has); here they step through the area
indexes and the card's world table with the overlay's own rule (`goToArea`: a
loaded room is entered in place with `RequestTeleport`, any other reloads the
world into it). RELOAD ROOM is the overlay's Reload. Room names come from
`PortTracker::RoomNames` ("Area N" while one loads); WORLDS lists the card's
named worlds. The shared `vr_menu.h` and its test also carry Echoes' LIGHT /
DARK WORLD row and dark room list, shown only when `View::dimensions` is set.

## VR water/fog visibility merge guards (beta.6 local testing)

Water plane submission must not reject bounds behind the simulation camera:
the HMD can be facing those bounds. Keep headset PreRender and water-patch
frustum checks. CPU fog box near caps must use tracked head orientation and
position, not the simulation view. Retain full-eye fog composites and separate
per-eye Z16 depth copies. Disabling headset culling or losing tracking must use
an empty CPU frustum, never fall back to vanilla camera culling. Review these
paths after upstream renderer merges; stereo replay cannot restore geometry
removed by CPU visibility or fog clipping.

## VR: upstream 0.35 local testing merge (2026-10-28)

Merged Odrannnn/MetroidPrimePort `port` at `011c131db` (298 incoming commits)
onto PrimedGun `5b60fce16`, on a local testing branch. Main and releases are
unchanged until the testing branch is explicitly approved for pushing.

Upstream now uses the old spare ShaderConfig bytes for clip planes, silhouette
shells and thermal flags. VR replay flags move to four explicit extra bytes,
with cache layout epoch 3. Old user GX cache rows are invalidated. The 3,173-row retail VR seed is
converted explicitly: old byte 10 moves to currentPnMtx at byte 12, old byte
11 bits 0-5 move to byte 13, and its lighting/decal bits move to upstream
bytes 10/11; the four-byte extension shifts attributes by four. Config version
16 and seed epoch 3 are validated. Shader compilation on the first test launch
can still be slower. Do not overlap these flags to preserve an old cache layout. Regression:
`StereoShaderLayout.UpstreamFlagsDoNotOverwriteEyeReplayFlags`.

Keep per-eye depth copies and full-eye retail fog bounds. Immersive VR retains
the existing pause/menu routing and skips the new mono inventory HDR/silhouette
composites; desktop pause lighting remains available. The new cannon depth
prepass is skipped in VR because it uses the desktop gun and exposure camera.
Remastered cannon hologram transitions use the tracked model transform. Native
vertex shadow entries are retained and rewritten to the correct eye uniform
binding; their regression checks all three stereo shader modes. Keep
the previous EnvFX and third-person guards, HMD minimap/billboards, roomscale,
left-hand model mirroring, cannon targeting and camera comfort behavior.

Windows testing uses upstream's new Dawn package rather than the old cached
SDK. This merge does not establish headset rendering correctness: compare
fog, beam switching, visors, pause inventory, HUD, morph transitions and
cinema direction in the headset before promoting it.

Windows build passed with Dawn v20261027.212404. Full CTest: 719 passed,
one skipped (entity schema generation requires the Linux clang-19 tool).
The per-eye fog, native-vertex stereo shadow, shader-layout separation and
VR menu/controller regression tests pass. Headset confirmation remains required.

## VR: upstream rendering merge checks (2026-10-25)

Upstream targets a desktop camera. A clean merge and passing desktop tests do
not establish correct stereo rendering. Audit changes to EFB copy formats,
depth attachments, copy uniforms, screen projection/crop rectangles, custom
draws and post-process encoder tasks against both per-eye replay and Quest
multiview. Preserve the HMD-aware camera, billboard and reticle paths.

The 0.32 merge changed retail fog copies from A8 to Z16. The stereo path
excluded depth formats, so both eyes sampled the mono depth copy. Depth
copies now get separate eye targets and use each eye's depth attachment;
VR fog also avoids crop bounds computed from the desktop camera. The user
confirmed the lava and normal fog correction in-headset. Regression tests:
`SceneHdrTest.RetailFogDepthCopiesHaveSeparateEyeTargets` and
`StereoFogCopy.DepthReadsEachEyesDepthAttachment`.

Do not restore colour-only copy gates or assume a new native custom draw
replays into the eyes. The new Remastered EnvFX weather draw is mono-only,
so immersive VR retains the tracked retail GX weather renderer until EnvFX
has a stereo implementation. The merge also preserves partial-clear scaling
for eye resolution and keeps mono HDR compositing/desktop third-person out
of the immersive view. Those protections need review on future merges too.

## VR: pipelined rendering on the Quest (2026-10-22)

`vr_pipelined_rendering` has been on by default on Android since 5e3ebaa87,
but it did nothing there: `PipelinedCycle` only runs on a backend whose
`SupportsPipelining()` is true, and only the D3D12 one was. The Quest's direct
presentation backend now implements the same contract (`openxr_d3d12.h`): the
next packet is located and published as soon as the game picks up this one,
so the game records frame N+1 while Aurora encodes N, for one frame of
latency. The AHardwareBuffer bridge (Direct to headset off) and PC Vulkan
still run render-first.

Quest 3, Chozo Ruins plaza (save state slot 1, 702 draws), render scale 0.85,
multiview, `MP_FRAME_STATS=1` in every run, 28 s of the game's VrApi lines:

| Refresh | Render-first | Pipelined |
|---|---|---|
| 72 Hz | not measured | 72 FPS, 0 stale/s, GPU 4.8 ms |
| 90 Hz | 74 FPS, 17 stale/s, GPU 5.8 ms | 90 FPS, 0 stale/s, GPU 5.2 ms |
| 120 Hz | 71 FPS, 50 stale/s, GPU 5.0 ms | 120 FPS, 4 stale/s, GPU 5.1 ms |

- `platform/vr/openxr_vulkan_direct.cpp`: D3D12's packet states (pending, one
  queued behind it on the retained swapchain pair, active), two submission
  results by token, `LocatePacket` / `ArmPacket`, and `EyesResizing`. Where it
  differs from D3D12:
  - Each packet carries the session run and reference-space change its poses
    were located in (`PoseOrigin`). D3D12 still overwrites
    `render_session_serial_` at `LocatePacket(N+1)`, before `FinishFrame(N)`
    reads it.
  - Retired eye pairs are reaped in `ArmPacket` behind a submitted packet, the
    only moment of a pipelined cycle when Aurora holds no targets
    (`aurora_vulkan_direct_forget_targets` refuses otherwise). D3D12 never
    reaps while pipelined.
  - `SupportsPipelining` needs two images or more per swapchain: a queued
    packet's image comes from the pair on display.
  - A session that stops with a packet queued waits up to 100 ms for that
    packet's submission when it cannot be cancelled, instead of abandoning its
    images, which would also keep that pair from ever being resized.
- `extern/aurora/lib/webgpu/vulkan_direct_interop.cpp`: `Encode` waits up to
  20 ms for its packet's targets, as the D3D12 bridge does, since `ArmPacket`
  runs right after the previous packet's submission. A cancelled token skips
  the wait.

Checked on the Quest 3 at the desk (proximity automated): the log reads
`OpenXR Vulkan pacing: render-first, pipelined`; three save-state reloads at
90 Hz, the virtual screen and immersive switches around them, and a console
`quit` (the session stops with packets in flight, then Shutdown) ran with no
skipped eye copy, no unarmed packet, no fault, and flat memory. The desk could
not reach a render scale change from the VR menu while pipelined (the resize
and retire path), the VR menu's panel, or taking the headset off (`prox_far`
does not stop the session); the user then played the build in the headset
before the commit.

## VR: an empty multiview eye pass faults the Quest 3's GPU (2026-10-19)

beta.1 (upstream port 0.30.0) crashed on the Quest 3 with Multiview eyes on: a
few frames after the presentation turned immersive after a save load, a resume,
a save-state load from the VR menu or the Artifact Temple's crater warp, the
kernel logged "adreno-gen7-gmu CP opcode error", Dawn "vkQueueSubmit failed with
VK_ERROR_DEVICE_LOST", and the render worker aborted. Multiview off never
crashed; Dawn's validation sees nothing wrong.

The cause, from the kernel log against a per-pass count of the draws each eye
pass issues: every Vulkan multiview render pass that issues no draw at all is
one CP opcode error on the Adreno 740 (deterministic: four empty passes, four
faults), and kgsl kills the context after three faults within two seconds,
which Dawn reports as the device lost at its next submit. Passes with nothing
in them come from the frames a save state or world load records (four frames
of viewport and scissor commands only), and from upstream 570dc7709, which
builds every Android build's pipelines on first use instead of at startup
(issue #162): the first immersive frames then replay passes whose draws all
wait for their pipeline, so the HUD pass was empty for four frames and the
world pass had 205 of 374 draws. That is why beta.1 crashed on the first save
load while 0.28 and 0.29 (precompiled) only crashed on later reloads.

- `extern/aurora/lib/gfx/encoding.cpp`: `stereo_multiview_pass_draws` scans the
  pass for a GX draw with a built multiview pipeline and staged eye uniforms, or
  a clear with its multiview pipeline; when there is none, the pass replays per
  eye (`render_stereo_eye_pass`, whose views exist under multiview too), which
  honours the same clear and load semantics and faults nothing. Draws whose
  multiview pipeline is still building are skipped there as before.
- `platform/main.cpp`: the OpenXR build builds the cached pipelines at startup
  on Android again (6.4-7.0 s behind the title and the compile toast on a warm
  Quest 3 cache); only a low-RAM device (under 4 GiB or `isLowRamDevice()`)
  builds them on first use. `MP_PIPELINE_LAZY=1` still forces first use.
- `extern/aurora/lib/gx/command_processor.cpp`: the eye passes' multiview
  pipelines (MultiviewClip, MultiviewFull) are looked up blocking, so a config
  the cache lacks waits for its build (a one-off hitch; 260 ms with every
  multiview pipeline missing) instead of thinning a multiview pass. Per-eye
  passes (PC VR, multiview off) still skip a draw whose pipeline is building.

Desk reproduction on the Quest 3 (headset on the desk, proximity automated,
`MP_SKIP_CUTSCENES=1 MP_FAST_BOOT=1`, logs read back over adb): a save-state
load through the console (`state load 8`, Artifact Temple) faulted 2 of 2 times
before the change (3 empty passes, 4 faults each) and 0 of 3 after; the console
warp to the Crater Entry Point and 3 cold boots into the Landing Site ran with no
fault, and the kernel log showed none across the run. Before the precompile
change, the Landing Site boot alone faulted in about 7 of 10 boots. Ruled out
on the way: Dawn validation (clean), the storage clamp, passthrough, shadows,
room geometry on the GPU, deindexing, direct presentation, pipelined
rendering, the EFB resize rework, Dawn's recycled-memory release, the staging
spill, and serialising pipeline creation against Queue::Submit.

## The map screen draws its rooms in one batch (2026-10-12)

On the Quest 3 the map screen was the slowest screen in the game: one GX draw
per room surface, outline and door face, about 5,250 at the Chozo Ruins plaza.
On the virtual screen it ran at 36 FPS of 90; the 3D map in the headset's view
(which draws the live world too) stalled at about 1 FPS with multiview. The HUD
minimap's ordered batch (`PortMapBatch`) now covers the map screen
(`MP_MAP_SCREEN_BATCH=0` keeps the old path), its records are kept across
frames and handed to the FIFO as one display list instead of four GX calls per
vertex. The virtual-screen map now holds 90 FPS (82 draws, 1.9 ms of GPU) and
the 3D map runs at gameplay's rate there (66 FPS, 710 draws). Measurements,
the profile and what remains in `docs/CHOZO_PERFORMANCE.md` ("Map screen
batch").

## VR: a render scale change no longer leaves the eyes swapping sizes (2026-10-12)

The user lowered `vr_render_scale` in game (PSVR2 on SteamVR, RTX 3090, eyes
4808x4904 at scale 1 with 4x MSAA) and the frame rate got worse, not better.
The log had ~5,000 pairs of "Stereo eye N replay target" lines alternating
between two sizes: Aurora made both eyes' targets again every frame.

- The backends' two eye swapchain pairs take turns (one shown, one written),
  and `ResizeWritablePair` rebuilds only the written one, only with no packet
  in flight. Pipelined pacing (D3D12 only) drained one cycle per new scale:
  one pair was rebuilt, the other kept its size until the pipeline next
  drained, and the packets alternated sizes every frame meanwhile. The
  integration now keeps the cycles plain while `EyesResizing()` (a pair not
  at the size aimed for, rebuilds still allowed).
- A slider's drag also ran into SteamVR's swapchain cap
  (`XR_ERROR_LIMIT_REACHED`, -10): each rebuild keeps the replaced pair alive
  for `kOpenXRRetiredSwapchainCycles`, and a refusal aims back at the refused
  pair's size, which the other pair may have to be rebuilt to again.
  `vr/openxr_eye_resize.h`'s `OpenXREyeResizeGate`, in all three backends:
  no rebuild while a retired pair lives (the session holds the two pairs in
  use plus the one being made), and after two refusals of one request no
  more until another. The packets still alternate for about eight frames per
  change while the first pair's old images are kept.
- Tests: `port_vr_eye_resize_tests` models the pairs, the retired delay, the
  runtime's cap and pipelined pacing (the old rules reproduce the endless
  swap; a change, a drag, a refused size and a refusal both ways settle).

## VR: the rumble split by source, cannon on the gun hand (2026-10-12)

The user asked for the charge shot to rumble only the gun hand's controller
while landings and damage rumble both. The VR side could not tell them apart:
`CRumbleGenerator` mixes every effect on port 0 into one pulsed motor, and the
PADControlMotor hook only saw on/off.

- `CRumbleManager::Rumble` is the only place that knows the effect. On
  TARGET_PC it goes through `PortRumble(..., EPortRumbleSource)`: while the VR
  pad owns port 0 (`PortVr::VrPadOwnsPort0`), the arm cannon's effects play on
  the generator's port 1 voices and the grapple arm's on port 2, each pulsed on
  its own; a pad, or the headset in Gamepad mode, gets everything on port 0 as
  before. Arm cannon: `kRFX_PlayerGunCharge`, `kRFX_PlayerMissileFire`, the
  Wave Buster's lock bump (`kRFX_PlayerBump`, named at its call site). Grapple
  arm: `kRFX_PlayerGrappleFire`, `kRFX_PlayerGrappleSwoosh`. Everything else is
  the body. The port rides in the handle's bits 4-5 (CRumbleVoice's handles are
  `owner << 8 | channel 0-3`), so `StopRumble` stops the effect where it plays.
- The recoil of charged shots, charged Plasma, Super Missiles, the Flamethrower
  and the Wave Buster rumbled through their camera shake
  (`CCameraManager::Update`: `kRFX_CameraShake`, gain 1, priority 2). The
  headset skips those shakes, so it had no rumble on them at all;
  `CRumbleManager::PortRecoilRumble` now plays that same pulse from the arm
  cannon where the shake is skipped.
- `vr_pad.cpp`'s motor hook (`ClaimRumbleMotors`, was `ClaimPortZeroMotor`)
  takes ports 0-2 and feeds three channels (`OpenXRSetRumble(amplitude,
  RumbleChannel)`; `OpenXRClearRumble` stops them all). Ports 1 and 2 are always
  claimed once the hook is in: the game rumbles no other port, so an effect
  left playing there when the controllers let go never reaches a real pad.
- `OpenXRInput::UpdateRumble` gives each hand `RumbleHandAmplitudes`
  (header-only `platform/include/vr/vr_rumble.h`, test `port_vr_rumble_tests`):
  new target `split` = body on both, cannon on the gun hand
  (`vr_use_right_hand`), grapple on the off hand, each hand the stronger of
  its two. `both` / `left` / `right` play the strongest channel on their
  hand(s), as before.
- `vr_rumble_hand=split` is the new default (`PortVrSettings`, launcher keys,
  the VR menu's Reset Controller). The VR menu cycles SPLIT -> BOTH -> LEFT ->
  RIGHT; the F1 VR tab has a Rumble target combo now; PC launcher and Quest
  panel list it first, with a note. A port_settings.ini that already holds
  `vr_rumble_hand` keeps its value. Importing a PrimedGun config still maps its
  rumble_hand_mode 0/1/2 to both/left/right.

## VR: the pause menu, logbook and map stay in the headset view (2026-10-12)

The user asked for the message boxes' immersive treatment (previous entry) on
the pause menu and the map screen too, through PrimedGun's existing "Detach
game menu and map from view" (`vr_game_menu_screen_enabled`), off by default
now (launchers, VR menu, Reset Controller). Saved settings keep their value, so
a port_settings.ini written before still detaches them until it is unticked.

- `CInGameGuiManager::Update` notes the pause menu, logbook and map
  (`PortVr::VrNoteGameMenu`, kIGGS_PauseGame / PauseLogBook / MapScreen,
  opening, open or closing) and main.cpp publishes `VRGameMode::Paused` for
  them from the note, whether or not the world was drawn. Detached, they reach
  the virtual screen on their first frame (the pause menu and logbook used to
  wait out the 45-frame FrontEnd debounce over a frozen blur quad); in view
  (`PortVr::VrGameMenuInView`), the pause blur keeps the world live as for a
  box (`CPauseScreenBlur::PortVrSetLiveWorld` now takes every paused state).
- The area texture dump is skipped in view: from gameplay, these three
  screens defer their state change until the world stops being drawn, then
  dump up to 1 MB of the room's textures (the GameCube's memory budget) and
  make the screen (`EnsureStates`). With the world live, `EnsureStates` makes
  the screen at once and keeps the textures. Brought into view after a dump
  (the setting unticked mid-menu, the headset put on), the textures are
  reloaded first and the world goes live once they all are
  (`PortVrRefreshPausedScreens`, renamed from `PortVrRefreshMessageBox`);
  meanwhile main.cpp publishes FrontEnd, so the menu waits on the virtual
  screen rather than as a frozen picture over each eye.
- The pause menu and logbook go on the boxes' screen (held, or floating with
  `vr_floating_hud`). Every eye's depth is first reset to the far plane
  (`PortVr::VrResetEyeDepth`: an orthographic quad through a (1, 1) depth
  window, compare always, depth write only).
- Their 3D models (the inventory's Samus, the logbook's artifacts, the
  options' GameCube) stand in 3D on that screen rather than flat on it:
  `PortVr::VrPauseModel3D`, constructed in `CSamusDoll`, `CArtifactDoll` and
  `CGameCubeDoll::Draw` right after their own camera is set, resets the
  eyes' depth again (over the screen's panels) and draws the model through
  `AURORA_STEREO_ROUTE_ANCHORED_3D` (or the new `FLOATING_3D` with
  `vr_floating_hud`) with a placement (new FIFO command
  `GX_AURORA_STEREO_PLACEMENT_3D`, `AuroraSetStereoPlacement3D(scale, x, y,
  z)`: the draw's camera space scaled and moved in the anchor's space) that
  puts the model's origin 0.15 m in front of the screen at the angular size
  its flat picture had (from the model camera's vertical focal term and the
  origin's depth), so it keeps its place in the menu's layout with real
  depth. Their lights are directional, so the per-eye lights need no scale.
  The Phazon Suit's shimmer on the inventory's Samus is skipped then: it is
  a pass over the whole viewport through a mask of the doll's pixels.
- The head-locked HUD (frames, reticles, minimap) is not left blurred in front
  of the eyes: it dissolves out with the game's own HUD static
  (`CSamusHud::Draw`'s alpha) as the pause blur comes up, and back in as it
  lifts (`vrHudFade` = 1 - blur amount while the world is live under the
  blur); the targeting reticles are dropped while it fades. The copy taken
  when the live view ends mid-box keeps the HUD, as the TV's does.
- The map screen is a 3D map held in front of the player. The TV map is the
  map camera's orthographic view squashed onto a plane in the HUD's space
  (depth scaled by 0.001, then 0). In view, `CAutoMapper::PortVrSetHologram`
  makes `CAutoMapper::Draw` build `planeXf` as the map camera's space scaled
  alike in every axis (its view's half-height to 0.45 m) and set 1.2 m ahead,
  drawn through the new `AURORA_STEREO_ROUTE_ANCHORED_3D` (perspective draws
  composed through the held anchor: true depth and parallax, held still; the
  anchor is held for the map even with `vr_floating_hud`). Perspective with a
  0.3 m near plane, no depth test (the map draws back to front as on the TV)
  and no minimap mask; the player icon's depth compare is off with it. The
  map screen's frame (legend, area name) and compass go on the screen behind
  and are drawn first (`CAutoMapper::PortVrDrawFrame`), so the map draws over
  them as their depths say. The map is bounded: zoomed in on a large world
  its nearest areas would reach the face or pass behind the head, so its
  depth alone is compressed until the near side of the visible areas'
  volume (`CMapWorld::PortWorldVolume`, what `RecalculateWorldSphere`
  measures; measured here too while the map opens and closes, as the game
  only measures it once open) stays 0.5 m ahead, eased out and back in
  through the universe map. The 3D map follows the map state
  (`PortVrMapInView`), not the blur's live flag: the map's own opening and
  closing outlast the 0.5 s blur, and it hands back to the HUD's minimap
  once the automapper is back in its minimap state.
  Sizes in `platform/vr/vr_view.cpp` (`kMapHologram*`).
- The 3D map grows out of the HUD's minimap and shrinks back into it, as the
  TV map does, instead of appearing at the centre: the manager takes the
  minimap's place in the HUD camera's space (with the HUD spread) at the
  head-locked route's scales and its view's half-height there, and
  `CAutoMapper::PortVrSetHologram` moves the map's centre and size between
  that and its own with the automapper's interpolation, its depth flattened
  to nothing at the minimap. The held anchor was placed where the head faced
  when the map opened, so the start is matched to where the head has the
  minimap now: `AuroraSetStereoPlacement3DFollowHead` (same command, four more
  floats) moves and turns each eye's placement that share of the way into
  the head's own space as the head-locked route has it, the point along a
  straight line and the rest about it (`stereo_replay::follow_head`, a
  quaternion share of the anchor-to-head turn), so turned away while the map
  is open, it still shrinks into the minimap where it is, facing the eyes.
  In the morph ball the minimap is on the ball HUD's screen, which the map's
  anchor holds: the map starts there instead (where the HUD camera's picture
  puts the minimap on `PortVr::VrScreenPlane`), without following the head.
- Tests: `port_vr_policy_tests` (Paused in view by default, detached at once,
  the content tag through a menu in view); `port_vr_stereo_tests` (a point of
  the head-locked space followed into the held anchor's after the head turned: all, none, half).

## VR: message boxes stay in the headset view (2026-10-11)

A modal message box (`CMessageScreen`: item pickups, "Game has been saved.
Energy fully replenished.", scan log unlocks, the 100 % items box) and the
in-game save prompt (`CSaveGameScreen`) turned the headset's view into the
virtual screen with a still picture. The user asked for the immersive view to
stay, with the head still tracked, the pause blur and the CRT scan lines over
the whole view, and the box on the 2D screen.

How it switched: not through `VRGameMode::Paused`. Nothing ever assigns
`CStateManager::kGS_Paused`, so main.cpp's Paused branch only sees the map
screen. For a box, `CPauseScreenBlur::Draw` takes one persistent copy of the
framebuffer (after the HUD and the minimap) and then clears `x50_25_gameDraw`.
`CMFGame::Draw` stops drawing the world, main.cpp publishes FrontEnd, and the
policy shows the virtual screen after its 45-frame debounce (the eyes showed the
stale blur quad meanwhile). The pause menu and the logbook still go that way, so
`vr_game_menu_screen_enabled` only ever governed the map screen.

- `VRGameMode::Message` (appended, the log prints the value as a number) and
  `PrimeVRPolicyConfig::message_box_immersive`: Immersive when on, the virtual
  screen when off, at once either way (no debounce). The flag is a safety
  change like its siblings. `PrimeVRPolicyPresentationFor(mode)` answers what
  a mode would show without publishing it.
- `CInGameGuiManager::Update` notes the box at its end
  (`PortVr::VrNoteMessageBox`: kIGGS_PauseHUDMessage or kIGGS_PauseSaveGame,
  opening, open or closing, and whether a cinematic camera is current); the
  destructor clears it. main.cpp publishes Message from the note whether or
  not the world was drawn, or Cinematic for a box under a cinematic camera, so
  that one follows `vr_cinematic_screen_enabled`.
- `PortVr::VrMessageBoxInView()`: the note, the headset running, and the policy
  answering Immersive for the box's mode. Then `CPauseScreenBlur` keeps the
  world drawn (`PortVrSetLiveWorld`, only in its message and save states, so
  the map, pause and logbook screens still dump the area textures once the
  world stops) and calls `CCameraBlurPass::FreePersistentFbTexture` before
  each draw. That only drops the "already copied" flag, so the blur copies the
  frame again with its persistent, opaque look. The copy is made under the
  WORLD route, so aurora takes it from each eye (the RGB565 conversion is the
  X-ray visor's path), and the blur quad, the tint and the scan lines are
  orthographic draws replayed identically into both eyes. Drawing the world
  while `CMFGame` is paused is safe: `PreRender` and
  `DrawWorld` only read state, and the world's clock is the simulation's.
- `CInGameGuiManager::Draw` keeps `drawVisor` on while the world is live, so
  the visor, the HUD and the minimap stay under the blur as the TV's still
  shows them (otherwise they vanished once the blur was up). The save prompt
  and the box go on the new `AURORA_STEREO_ROUTE_ANCHORED_SCREEN`: a plane of
  the menu screen's size and distance, as the morph ball HUD's, but held
  still. The first immersive frame after `aurora_set_stereo_screen_anchor`
  holds it places it upright ahead of the head's facing, at the head's
  position (`stereo_replay::upright_screen_anchor`: the head pose without its
  pitch and roll; looking straight down or up, the head's up gives the
  facing); the head then looks around it. `PortVrRefreshPausedScreens` holds it
  while the world is live, so each box and each save prompt is placed where
  the head faces when it opens; a release, or a frame that is not immersive,
  drops it, and with none placed the route draws like `SCREEN_2D`. A recentre
  or a height set while it is up places it again: the stereo packet now
  carries the tracking origin's generation (`AuroraStereoFrame::originGeneration`,
  set after `BuildPublishedFrame`'s base latch), so it is placed in the same
  centre space as the eyes that draw it. The user
  first had the morph ball HUD's easing plane (`FLOATING_HUD`) and asked for
  a fixed one. Either screen route lays the draw's mono picture on the plane,
  so the save prompt's frame (its camera 4.7 units from the text, znear 1)
  needs nothing, where a head-locked route would have put it inside the near
  plane at the default HUD distance. Their depth window is (0, 0), the
  automapper frame's: the world,
  the HUD and the minimap's depth mask are drawn in the same frame now. The
  box's panels are flat at one depth and its video band is masked to them by
  a GEQUAL test, so a single depth keeps the TV's layering (checked from the
  CMDL bounds: every panel at y 0, the band 1.68 units behind).
- The save prompt's `model_corners` sit above its picture, where the TV never
  shows them. The held plane does not crop at the picture's edges, so
  `CSaveGameScreen::Draw` hides them while the box is in view.
- Changes while a box is up: main.cpp hands the in-view answer to the blur
  before every presented frame (`CInGameGuiManager::PortVrRefreshPausedScreens`),
  since the setting or the session can change between game ticks (90 or 120 Hz
  frames, 60 Hz ticks). Leaving the live view with the box up takes one fresh
  copy after that frame's world and then stops the world, as the TV does: the
  world's own copies (refracting particles, glass, the space warp) reuse the
  spare buffer at other sizes, so the copy last taken cannot stand in. The
  visor and the HUD are drawn for that copy (`PortVrHudUnderBlur`), as the
  TV's copy holds them. With
  the setting off, main.cpp keeps the box's mode for the frame it closes on
  (it draws the world after a frame that did not), so the screen does not
  re-anchor at the head for one frame.
- Input is unchanged: `VrNoteInGameMenu` keeps the classic layout, where the
  right controller's primary button is GameCube A.
- Dismissing a box no longer recentres the view: the presentation never leaves
  Immersive, so the origin is not latched again.
- Setting `vr_message_box_immersive`, default on: F1 VR tab ("Message boxes in
  the headset view", virtual screen section), VR menu CONFIG "MESSAGE BOX IN
  VIEW" before RESET CONFIG (the calibration pages are full), both launchers'
  Calibration tab ("Keep message boxes in view") and their Reset Controller
  lists, with RESET CONFIG and the VR menu's resets.
- Tests: new `port_vr_policy_tests` (the policy had none: each mode's
  presentation, the immediate switch, the constant content tag through a box,
  the front-end debounce); `port_vr_menu_tests` (the new row, the reset row
  moved to 11, the screen anchor with a Message frame); `port_launcher_tests`
  (the key's default).
- Setting `vr_floating_hud`, default off, for the morph ball HUD and the
  boxes together: on, both use `FLOATING_HUD` (Nobbie248's easing plane, the
  ball HUD's only placement until now); off, both go on the held screen
  (`ANCHORED_SCREEN`), placed where the head faces when the ball's HUD comes
  up or a box opens; a box opened in the morph ball shares the ball HUD's
  screen, which stays with the ball's camera. Not `SCREEN_2D`, the ball HUD's
  placement confirmed on 2026-10-07: since the ball camera's entry yaw
  (10-09) and room scale (10-11) the centre space is turned by the head's
  yaw at morph time and shifted by the walked offset, so a screen fixed in it
  sits off to the side or too close. With the setting on, the screen is not
  held. F1 VR tab (virtual screen section),
  VR menu CONFIG "FLOATING HUD" (the PC's CONFIG tab now has three pages,
  RESET CONFIG alone on the third), both launchers' Calibration tab and
  Reset Controller lists. Read at draw time, so it applies at once.
- Scan lines fixed in the world: while the world is live the blur's
  `kFS_ScanLinesEven` filter (lines in 480-line picture units, so glued to
  each eye's view and moving with the head) is replaced by dark bands at
  fixed elevations on a sphere around the camera, routed
  `AURORA_STEREO_ROUTE_SKY` (the head's rotation only: they stay put, at
  infinity, without disparity). 0.8 degree pitch with the TV's half dark,
  half gap, from 88 degrees below the horizon to 88 above, the same
  0xc0c0c0 multiply faded in with the blur (`PortVrDrawWorldScanLines` in
  CPauseScreenBlur.cpp). Each band is a strip of 48 flat sides, turned half
  a side so none has a corner straight ahead: a first try with 12 sides
  sagged up to a degree between corners and showed the lines as chevrons.
- No vignette in the headset: the blur's quarters filter multiplies the view
  by `TXTR_MapLightQuarter` (white at the centre, about a quarter as bright
  at the corners) tinted toward `PauseBlurFilterColor`. While the world is
  live it is replaced by a full-screen multiply by the tint alone, which is
  what the picture's centre gets; the virtual screen keeps the TV's filter.
- Known looks to judge in the headset: the copy is half size, RGB565 and
  sampled nearest, as on the TV, so the view softens for the box's duration.

## VR: PrimedGun's own shader list, and the compile toast in the headset (2026-10-11)

The PC compiles upstream's pipeline seed in the background at startup and
shows ImGui's "Compiling shaders N / M" toast. The Quest shipped no seed (its
rows are mono, indexed, MSAA 1 configs the fork never asks for), so it
compiled each room's shaders on the first visit (up to 1.5 s stalls,
skipped draws), and no ImGui window reaches the headset, so the toast was
never seen there. PC VR got no eye pipelines from upstream's seed either.

**The seed.** `assets/primedgun_pipeline_cache.db`, built by
`tools/primedgun_seed.py` from the caches already saved on the dev PC (PC VR,
PSVR2 on D3D12, MSAA 4) and the dev Quest 3 (pulled from a debuggable APK with
`run-as`): alpha.2's cache, and the cache of a 16-minute session played with
this change's first seed (1026 configs that seed lacked). 3173 GX rows, retail
only, de-indexed only, at one sample, with the alpha.2 rows' hudSample cleared
(407 Quest rows: world materials set it before ecf519cf, and the Quest cache
held them at epoch 2 because alpha.2 ran after a HEAD build had already
purged). Every MultiviewClip row has its EyeClipImmediate twin and the other
way round, and every eye row its mono twin, so one file serves every device:
1119 mono, 1019 MultiviewClip, 16 MultiviewFull, 1019 EyeClipImmediate. A
Quest 3 keeps 2154 of them, a PC VR start or a Quest 2 2138, a flat start the
1119 mono. Rows a cache only held because aurora had
merged upstream's seed into it are dropped (the PC cache held all 2209); rows a
device recorded stay even when they normalise to an upstream config. `check`
is the ctest `port_primedgun_pipeline_seed`.

**Aurora.** A second seed slot (`AuroraConfig::pipelineCacheExtraSeed*`),
merged after upstream's: embedded in the PC executable, unpacked into
`filesDir` by the Quest activity (the APK still carries no upstream seed). A
seed whose SQLite `user_version` is not 0 is PrimedGun's: it must equal
`PortGxLayoutEpoch` (else it is ignored with a warning), only current GX rows
are taken, each takes the device's MSAA sample count (a shadow pass keeps one),
and its key is hashed again (the file's hash column is a placeholder). Only
the eye rows this device draws with are kept: MultiviewClip and MultiviewFull
when multiview is supported, requested (`vr_multiview`, pushed before
`aurora_initialize`) and MSAA is 1, EyeClipImmediate otherwise; none when the
headset won't run (`MP_PIPELINE_SEED_EYES=1` takes them anyway, to check a new
seed compiles on a desktop). Upstream's seed merges as before.

**Rows of other settings stay out of the startup compile.** A cache keeps
every config a player's settings ever produced, and aurora compiled all of
them at every start: one Quest session at MSAA 4 would have added ~1100 rows
compiled at every later start at MSAA 1, never drawn, never freed. The load
now skips GX rows whose sample count isn't the device's (shadow passes keep
one) and eye rows of the eye passes this device doesn't use (the same test as
the seed's, `gx_row_drawn_here`). They stay in the file for when the setting
comes back (then compiled when drawn; their Dawn blobs are pruned meanwhile).
A flat PC start still compiles the eye rows of the player's own VR play, so
they stay warm for the next VR start. This also stops upstream's 2209 rows
(all MSAA 1) compiling for nothing on a PC at MSAA 4.

**The headset toast.** PrimedGun v1's compile progress panel
(`BuildCompileProgressPixels`: "COMPILING SHADERS", the bar, N / M, "THIS CAN
TAKE A FEW MINUTES ON THE FIRST LAUNCH") on the VR menu's panel layer while
the menu is closed, in the image's top 384 rows (`OpenXRPanelLayer::image_rows`
crops the quad). It hangs across the top of the screen the game picture is on
(55% of its width, 5% below its top edge, 5 mm in front), or, with no screen up
(immersive play), 1.35 m ahead and 0.25 m up from where the head looked when it
appeared, upright, and stays there (a recenter or a session restart re-latches
it, as it re-places the virtual screen). Same setting and rules as the PC toast
(`show_shader_compilation`; it ends when the startup queue first drains), but
it waits a second instead of half, as v1 did, so a warm start does not flash
it. The menu takes the layer over while open.

Measured on the Quest 3 with the first seed (1635 rows; the Quest kept 1128,
desk runs, front end): cold (empty pipeline and Dawn caches, as a fresh
install) ready 64.6 s after startup on the 3-worker pool, 0 failures, slowest
811 ms; warm 1.3-1.5 s. PSS at the front end 1145 MB against 1054 MB with no
seed and an empty cache (native heap 214 against 134 MB): about 80 KB a
pipeline. The final seed's 2154 Quest rows were not timed cold (the headset
would not launch an immersive app unattended any more); by the same rates,
about 2 minutes cold, 2-3 s warm and about +175 MB PSS on a fresh install. A
player whose own cache already holds those configs pays that now anyway. PC
(RTX 5070 Ti, D3D12, 8 workers): a flat start merges the 1119 mono rows and
leaves the eye rows out; with the eye rows at MSAA 4, 2138 rows at 4x (upstream's
2209 rows at 1x skipped at load), ready 10.3 s cold, 0 failures; a warm start
with the first seed was ready in 0.63 s. A flat 1x start on that 4x cache skipped
its 1117 rows at 4x.

Not checked: the toast in a headset by eye (the user's 16-minute session logged
it shown at 410 / 941 and hidden 1.4 s after startup; desk runs sat in a dark
room with tracking lost), PC VR in a headset, a Quest 2, and how many
first-visit stalls the seed removes in play (rooms the caches never saw still
compile on the spot).

Also: `quest/Build-Quest.ps1 -Configuration debug` failed at
`preReleaseBuild` (a debug assemble configures the release variant too); the
shared-key flag is now passed for both.

## VR: no multiview on an Adreno 6xx (Quest 2, Quest Pro) (2026-10-10)

A Quest 2 player (alpha.1) saw green and red blocks among the particles of a
charged shot's impact (Frigate wall): solid squares of 2x3 to 17x12 pixels in
his video, off any grid and moving with the sparks, so drawn content rather
than video damage. The same impact (PART 88576FD3, the charged Power Beam's
default collision effect) played on the Quest 3 through the console (`fx
88576FD3 4`, frozen with `fx timescale 0` at four moments) drew right on
alpha.2 and on the branch head. On the Quest 2, MULTIVIEW EYES off made it
right too: the bug is in what the Adreno 650 (driver 512.819.0, 04/2025)
makes of our multiview shaders, which the Quest 3's Adreno 740 draws right.
Particles fetch their vertices from storage buffers in the shader, while the
world's resident geometry has native vertex input, which may be why only they
broke; not confirmed.

Aurora now leaves the DawnMultiview feature off on any Adreno 6xx
(`multiview_unsafe_on_adapter` in webgpu/gpu.cpp), so the eyes take a pass
each, as with the setting off, whatever the saved `vr_multiview` says (alpha.1
players already have `vr_multiview=1` saved). The log says "Vulkan multiview
left off on Adreno (TM) 650". `MP_MULTIVIEW_ADRENO6=1` takes multiview anyway,
to try a fix on that GPU. The in-headset menu shows MULTIVIEW EYES as
UNAVAILABLE there (and ignores the click); the F1 VR tab already greys the
checkbox out when Aurora reports no multiview; the Quest launcher's note says
so.

Cost: multiview saved about 2 ms of GPU time per frame on the Quest 3; the
Quest 2's cost in a pass per eye is not measured (its log showed 90 Hz with
GPU 50-90 % busy under multiview). Untried: the clamped storage loads
(`storage_clamp=1`) under multiview on the Quest 2, which might keep multiview.

## Merged upstream port 20ef08e3 (2026-10-10)

Upstream's 19 commits since bc73f39f (2026-10-10 13:38 to 22:29): an Active
controller selector in Remap (player one from any connected pad, f8a9fa37,
20ef08e3), a reworked Remap editor, Reset configuration in F1 System
(7f16dbb2, e52fd42b), PAL map legend icon fixes, and presentation fixes for
the morph ball and the scan freeze (#70). Three files conflicted:
CMakeLists.txt (the test list), aurora.cpp (includes) and debug_ui.cpp.

- **Settings writes.** e52fd42b reports a failed write or close instead of
  logging a save. The fork keeps its temporary file and rename (an app
  killed mid-write keeps the old settings) and takes those checks: the
  temporary file is closed and checked before the rename; one that opened
  but could not be written is removed and the save stops, since the
  in-place write after it would truncate the old file on a full disk; the
  in-place fallback (a folder that refuses the temporary file or the
  rename) checks its write and close too. A failed save leaves the settings
  dirty, which is what stops the reset.
- **Reset configuration** moves port_settings.ini, controls.toml, imgui.ini,
  controller_ports.dat, keyboard_bindings.dat and the `*.controller`
  mappings into a backup folder in the user folder and quits through the
  normal exit, so the headset shuts down as usual. The `vr_*` lines go with
  port_settings.ini: VR settings and calibration return to their defaults.
  The fork keeps `vr_cannon_texture_slot` with the disc paths
  (port_config_reset.h, tested): the cannon textures it names stay in
  `user_textures/000_primedgun_cannon`, which the reset leaves alone, and
  slot 0 would say those overrides are clear. Before its backup save the
  reset polls what the launcher wrote, as DrawUI's save does. Every fork save
  (SyncGameOptions, the VR settings and the VR menu, the background and exit
  saves) goes through SaveSettings, which `sConfigReset` stops. The Quest
  has no F1, so no reset there.
- **Active controller.** The PrimedGun pad is unaffected: it is a virtual
  status merged on port 0 after the bindings. Gamepad mode's "OpenXR
  Controllers" pad behaves as before while no Active controller is saved.
  Once a desktop pad is saved as Active controller, Aurora keeps every other
  pad off port 0, so Gamepad mode gets no input while that pad is unplugged
  (pick "OpenXR Controllers" there, or clear the choice); not changed. F1's
  controller settings no longer call the headset pad the touch overlay
  while the headset runs: its dead zones and remaps apply, for the session
  only, since Aurora saves no mapping for a virtual pad (F1 says so).
- **Interpolation (#70: 49fd705d, 05435688, 57951140).** Checked, no
  change. The camera snapshot is used only in the tick that wrote it
  (`PortSnapshotFresh`); headset frames with no tick (60 Hz simulation,
  72-120 Hz headset) keep the tick's generation and still blend, and a tick
  that skips `CCameraManager::Update` (scan-complete soft pause, pause)
  falls back to the simulation camera, levelled by `LevelVrBallCamera` like
  the other paths. `sPortCutNextUpdate` is consumed before the snapshot is
  stamped, so a snap turn still cuts. The fully morphed player now blends
  about the ball's centre; the morph and unmorph transitions keep the origin
  pivot, so the VR unmorph base still cuts as before. To check in the
  headset: above 45 degrees of roll a tick (a boost) upstream's rule snaps
  the roll while the centre stays smooth, which may judder at 90-120 Hz;
  report it upstream under #70 if it shows.
- **Left to upstream:** the Start+Back chord, F1's pad navigation and gyro
  still read enumeration slot 0 rather than the active pad, so with Gamepad
  mode's pad and a desktop pad both connected they can read the wrong one.

Tested: build/vr and build/nooxr 71/71 port tests (with upstream's
port_presentation_rules_tests and port_config_reset_tests, the latter
checking the kept cannon slot), gx_fifo_tests 247/247, and the Quest APK
built. A desktop boot to the Landing Site with VR on and no OpenXR runtime
ran clean. Not tried: Reset configuration, the Active controller selector,
and the morph ball in a headset.

## PAL discs in the launchers, vsync off in the headset (2026-10-10)

The user's answers to three of the bc73f39f merge's open questions (below):
both launchers accept a PAL disc as the game does, vsync is ignored while the
headset runs, and game options stay global.

- **Discs the launchers accept.** The game takes USA 1.00 (GM8E01) or PAL
  (GM8P01, experimental), disc 0, revision 0, and USA 1.01 and 1.02 only
  under `MP_DISC_ANY_VERSION` (platform/disc.cpp `PortDisc::Identify`,
  `IsAccepted`; 538f84f4, 12dc40e8). launcher/core/disc_probe.cpp now takes
  GM8P01 revision 0 as Ok; another revision of either disc is Wrong revision,
  and GM8J01 or a disc number other than 0 is Wrong game. `DiscInfo::Pal()`
  tells a PAL disc by its game id, whatever the check says. On the Quest,
  `QuestStorage.checkHeader` takes the same two. It gates more than the
  label: the copy's last check (DiscCopy), Play, and the game activity,
  which unsets `MP_DISC` on a problem, so the game would end at boot. The
  copy's first check is the JNI probe, i.e. disc_probe.cpp. The launchers do
  not mirror `MP_DISC_ANY_VERSION`: USA 1.01 and 1.02 still read Wrong
  revision. The PC's Play is not gated on the check, so the game still runs
  them under the flag; the Quest cannot set it. Both launchers show
  "Selected: <file> (PAL, experimental)" for a PAL disc, as the game's log
  calls its support experimental, and their select notes, setup notes and
  About tabs name USA 1.00 or PAL.
- **Card region.** The game keeps a PAL disc's saves on the EUR card,
  `<card base>/EUR/Card A`, and reads only GM8P saves there
  (`PortGci::CardRegion`, `IsGameFile`; 6295169e). The PC launcher's
  `LauncherPaths::cardFolder` became `cardBase` (`PortPaths::CardFolder()`),
  and Game Options > Open Memory Card Folder opens the selected disc's region
  (`CardFolderFor`). The Quest's `QuestStorage.cardFolder` follows the copied
  disc (`cardRegion` reads disc.iso's header). Either is USA when no disc is
  selected or its header is not read (a WBFS without a header copy).
  docs/NATIVE_PORT.md's memory card transfer text, upstream's and still
  USA-only there, now names the EUR card and GM8P files for PAL; on a merge,
  take upstream's wording once it does the same.
- **Transfer of PAL cards.** The PC's Transfer probes the selected disc and,
  for a PAL one, calls `PortGci::SetGameCode("GM8P")` first: PrimedGun.exe
  compiles port_gci.cpp but never set the code, which stayed GM8E. So
  `FindDolphinCard` looks in Dolphin's `GC/EUR/Card A` and
  `GC/MemoryCardA.EUR.raw`, and `ImportFolder`/`ImportFile` copy only GM8P
  saves, into `EUR/Card A`. The search for an old PrimedGun card
  (primedgun_import.cpp) takes the region: it scores `MemoryCardA.EUR.raw`,
  looks for `01-GM8P-*.gci` in `GC/EUR/Card A`, and skips raw cards named for
  another region (before, a USA install could pick `MemoryCardA.EUR.raw`,
  which imports nothing). The "not found" messages name the disc's region.
  After a Transfer the old launcher's selected disc is adopted only when its
  region matches the card just filled. The Quest's zip Transfer takes
  `GC/MemoryCardA.<region>(.N).raw` or the GM8P/GM8E GCIs of
  `GC/<region>/Card A` for the copied disc's region, and stages the raw as
  `MemoryCardA.<region>.raw`; a picked .raw, .gcp or .gci is staged as it
  is. The game imports pending_import into the mounted disc's region at the
  next start and skips the other region's saves. With no disc selected both
  launchers search and fill the USA card, so both setup notes say to select
  the game first.
- **The PC launcher's stored disc.** Its constructor now ends with
  `UpdateSelectedGame()` instead of `SetRunning(false)`, so a disc kept from
  the last session shows its name, PAL tag and Wrong game or Wrong revision
  warning at launch. Before, only a new pick did (since dad03036).
- **VR code with a PAL disc: checked, no change.** Nothing the fork adds to
  src/, include/ or platform/ (vr/ included) is tied to USA data: no asset,
  string-table, frame widget or DOL ids (`git diff bc73f39f de5a14bd`). The
  scan shield is loaded by name (`CMDL_ScanShield`); the sky, the title-card
  billboard and the beam wheel's items come from the level data or
  upstream's own fields; the HUD planes' tangents come from the frame
  camera at draw time, and PAL's frames differ only in text panes
  (e66acd52). The port reports NTSC and runs PAL at 60 Hz, so the headset
  pacing is unchanged. Room and world ids are the same on PAL (the cutscene
  skip tables, `MP_BOOT_WORLD 39F2DE28:B2701146`). Not verified without a
  PAL disc: whether PAL's arm-cannon textures hash as USA's (otherwise the
  cannon slots silently show the retail cannon), and the scan shield
  extension and `kHudBodyDepth`, tuned on USA's CMDL_ScanShield and
  FRME_BaseHud. Upstream gap, left alone: save states record no disc region,
  so the VR menu's LOAD NEWEST could load a state saved on the other
  region's disc. PAL has still never been played in the headset.
- **Vsync in VR** is ignored while the headset runs. debug_ui.cpp's
  `EffectiveVsync()` is the setting, but never under MP_TURBO nor while
  `PortVr::OpenXRIsRunning()`. F1's checkbox, the launcher's live edit and
  the first drawn frame all hand it to Aurora through `ApplyVsync()`, and
  DrawUI hands it again when it changes: in practice only when a PC runtime
  ends the session and leaves the game on the desktop, which the log reports
  ("vsync on now that the headset stopped"). Each call reconfigures the
  surface after a GPU sync, so Aurora is called on a change only. The stored
  `vsync=` stays, as F1 and the launcher show it, and applies again when the
  headset stops. The window only mirrors the headset, and its FIFO present
  at the monitor's rate in the render worker's end of frame would hold the
  headset loop to it (never measured). F1's Vsync tooltip, its Frame rate
  note, the PC launcher's VSync tooltip and the startup settings log ("on
  (off while the headset runs)") say so. F1's checkbox now also leaves vsync
  off under MP_TURBO, as the other two paths did. "Runs" is the pacing
  thread being alive, as for the frame caps and `HudWide()`: with the
  headset off the head the session idles, vsync stays off and the mirror may
  tear. Nothing changes in build/nooxr (`OpenXRIsRunning()` is false there)
  or on the Quest, which never presents the window while the headset owns
  the display and whose launcher has no VSync control.
- **Game options stay global** (user decision; upstream dba5bd7a). They live
  in the settings file's `game_options=` line, and loading a save keeps them,
  so the options a transferred Dolphin save carries (brightness, HUD
  opacity, invert Y, rumble...) are replaced by the global ones on first
  load, and the first start after updating begins from the defaults. Set
  them once in the game's Options. No code change, and no setup note.

Tested: build/vr and build/nooxr 68/68 port tests (port_launcher_tests
now checks GM8P01 revision 0 as Ok, revision 1 as Wrong revision, and the
region-aware card search), gx_fifo_tests 247/247, PrimedGun.exe relinked,
and the Quest APK built (Kotlin compiled). Desktop boots to the Landing
Site with the USA disc run clean (VR off, and VR on with no runtime). Not
tried: a PAL disc (none here), a Dolphin Transfer of a PAL card, and vsync=1
with the headset running.

## Merged upstream port bc73f39f (2026-10-10)

Upstream's 184 commits since 2d8d582d (2026-10-08 21:03 to 2026-10-10
13:31): experimental PAL disc support (PAL saves go to the EUR card), user
remapping (a binding engine with chords, layers and contexts, the F1 Remap
page and `controls.toml`; the beam shift is now default chords; the mouse
wheel cycles beams; a choice of button glyphs), more Remastered content
(X-ray and thermal visor posts, scan icons, Phazon Beam materials, muzzle,
charge, bomb, flamethrower and electric effects, morph ball glows), the sharp
scan window, crosshair opacity and colour, GX and FIFO speed-ups (uniforms
filled in place, a shader-info memo, bind groups keyed by handles, fewer
pipeline rebuilds, a pool of pipeline compile threads), an FPS cap slider and
a tick catch-up budget, 60 Hz movement values at any sim rate, game options
kept across launches, every setting copied into the log, a software
rendering fallback, a macOS build, the build revision as a generated source,
and upstream's own fixes for the two big-endian readers the fork had fixed.
Backup of the branch before the merge:
`backup/OpenXR-before-upstream-merge-2026-10-10`. Nineteen files conflicted;
upstream's code was also checked against the fork where git merged silently.

- **Build info and the launchers.** Upstream now generates the build
  revision as a source (074e531a, 6350679b): `generated/port_build_info.cpp`
  defines extern `kMpBuildRevision` and `kMpBuildVersion`, and the static
  `platform/include/port_build_info.h` names them `MP_BUILD_REVISION` and
  `MP_BUILD_VERSION`. cmake/BuildRevision.cmake writes the fork's
  `kMpPrimedGunVersion` into the same source (still read from
  launcher/CMakeLists.txt's `set(PRIMEDGUN_LAUNCHER_VERSION "...")`), and the
  header names it `MP_PRIMEDGUN_VERSION`. The `""` fallbacks in
  platform/main.cpp and debug_ui.cpp are gone, so a missing declaration fails
  the build, and the port_version test now wants "PrimedGun <version>
  (Metroid Prime native port". PrimedGun.exe and libprimedgun_launcher.so
  link no game code, so each compiles the generated source itself and takes
  the header from platform/include only: an older build folder still holds
  the old scheme's `generated/port_build_info.h`, whose literal macros would
  freeze the revision. The About tab passes the revision through
  `QString::fromLatin1`, since it is no longer a literal.
- **Big-endian model readers.** Upstream fixed both readers the fork fixed
  in 8796a7ab: b4dfc433 (`CSkinnedModelWithAvgNormals`, `NativeVectors`) and
  e3ad88a4 (`CAnimData`'s fallback box, `PortAccumulateModelBounds`). Both
  files are now upstream's, with one swap each, reads bounded by the arrays'
  sizes, and no `PortReadBigVector`. Take upstream's versions on later merges
  and never add a second swap (the 2026-10-07 ice beam entry says so too).
- **Input rework.** Every desktop device now goes through upstream's binding
  engine (`PortInputDevices::Poll`, then `PADSetPortOverride` on port 0). The
  PrimedGun pad is still a virtual status (`PADSetVirtualStatus`) that
  `PADRead` merges after the override, so Remap, `controls.toml`, the beam
  chords and turbo never touch it: it is not remapped. Gamepad mode's
  "OpenXR Controllers" pad is an ordinary SDL controller, read raw by the
  engine, and follows the Controllers profile like any pad. The headset-focus
  OR (2026-10-08) now sits before `Poll`, so it feeds the engine's focus gate
  as well as the clearing after `PADRead`. The motor callback is untouched.
  1f31e327 removed the old twin-stick "L is a beam shift", which turned the
  VR lock plus the visor gesture into a beam pick.
- **Direct aim stands down for the PrimedGun pad.** Mouse aim and twin stick
  read as off while `PortVr::VrPadOwnsPort0()` (vr_pad.cpp's motor claim,
  held while the controllers own port 0); 8c902112 (mouse aim) and the
  presets now turn twin stick on far more often. Twin stick would eat the
  pad's C-stick (the beam wheel's pulse, the morph ball's right stick), and
  direct aim turns the look stick's turn into a strafe and switches off the
  snap turn and directional movement. Swap Scan/X-Ray reads as off too, so the
  visor gesture keeps left for Scan and right for X-Ray. The stored settings
  and the F1 checkboxes are untouched, and Gamepad mode keeps them.
- **Glyphs.** While the PrimedGun pad owns port 0 the prompts are the game's
  own GameCube ones (`PortPrompts::ActiveDevice`). The pad sends no SDL
  events, so before, the last key or pad touched picked the set. F1's
  "Button glyphs" (`prompt_glyphs=`, 6a175aa7) still wins.
- **Spring Ball on by default.** 24419e15 moved the controls settings into
  `PortInput::Settings` with `springBall = false`. The fork's default
  (5e3ebaa8) now lives there (port_input_settings.h), and
  port_input_settings_tests checks it; fresh installs would otherwise lose
  the right stick's spring in the morph ball. The other controls keys kept
  their names, and the launchers write none of them.
- **Per-eye uniforms.** c6f0f456 fills draw uniforms in place in the frame's
  write-mapped buffer. GX draws keep the fork's three-argument
  `build_uniform`: it fills the CPU snapshot (or a scratch buffer), copies it
  once with `push_uniform` and stages the eye copies from those CPU bytes,
  because the eye copies and the draw-merge snapshot must not read back
  write-combined memory. That is still one copy fewer than before the merge.
  Upstream's in-place fill lives only in the one-argument overload, which
  nothing calls. Its `map_uniform` now keeps `push_uniform`'s headroom (a
  multiview draw binds an eye-pair window past the uniform), and a comment
  above the stereo overload gives the rules if it ever fills in place.
- **PBR uniform size.** c6f0f456 also counts `pbr_shield` in the PBR uniform
  size; 128 bytes were written past the count. That was a latent fork bug:
  `staged_multiview_mode` found the eye data off by those bytes ("Multiview
  uniform data lies ... bytes on"), so the Quest dropped every PBR draw from
  its eye passes and the PC (256-byte alignment) drew about half of them with
  the mono camera in both eyes. Remastered content had not been played in a
  headset.
- **Memo and bind groups vs stereo.** c3ea1cba's memo (shader info and
  shadow pipeline per config hash) holds mono configs only: the eye variants
  are built on a copy, and `cache.multiviewPipelineMask` is cleared before
  the lookup, so a hit never reuses the last config's eye pipelines. The eye
  variants are not memoized (below). `reset_draw_cache` clears the memo, and
  `shutdown_pipeline_cache` resets the last-pipeline shortcut that
  `touch_pipeline` trusts, for a future gfx re-initialization. edf63fc3's
  handle key moved into the fork's `build_texture_bind_group`, so the mono,
  multiview and per-eye groups all use it. The key starts with the layout,
  and eye stand-ins and array views are handles of their own, so no two kinds
  of group share an id. 19e221e2's field-by-field pipeline config keeps the
  fork's ShaderConfig bytes 10-11.
- **Eye-pass scissors** round every edge (`std::lround`), as afbc94b4 does
  for the mono mapping, so slices that share an edge in the EFB share it in
  the eye target instead of overlapping by a pixel and blending it twice.
- **`PortGxLayoutEpoch` = 2.** No ShaderConfig byte moved, and
  GXPipelineConfigVersion stays 15. But ecf519cf moved the port's HUD
  material flags out of the texture slot mask: before it, every world
  material with texture slot 0 or 1 set hudSample around its draw. Most GX
  rows that alpha.1 and alpha.2 cached are therefore configs no draw asks for
  any more, still compiled in the background at every start, now on several
  threads. The bump drops every GX row once. The cost is one cold start: the
  Quest, which ships no seed, compiles on its first room visits; the PC
  merges the re-recorded seed (853f55ee) back.
- **Remastered X-ray and thermal posts** (ca239f84, 530a5a48, 1e28066c,
  f4303c84) are encoder tasks on the mono EFB, which the eye passes don't
  replay. port_room_env.cpp's `XRayPostEnabled` and `ThermalPostEnabled` are
  false while `PortVr::VrImmersive()`: one gate for X-ray pass A
  (`CStateManager::DrawWorld`), pass B (`CPlayerVisor::DrawXRayEffect`), both
  thermal passes and the X-ray baked-light override (0.6). An immersive frame
  keeps retail's X-ray blur and thermal blends, which the fork already draws
  per eye, and retail's baked light; the virtual screen and the desktop show
  Remastered's posts. The game's call sites are upstream's again. As bloom
  does, the FIFO also skips a post recorded while `stereo_shadow::active()`,
  for a frame that turned immersive after the game asked. `XRayTick` and
  `ThermalTick` stay ungated: `CPlayerVisor::Update` doesn't run while
  paused, so a reset there would leave a paused virtual-screen frame
  mid-ramp.
- **Sharp scan window** (764058d8, 5c935ca2) is off while the headset runs:
  `PortDebug::SharpScanWindow()` checks `OpenXRIsRunning()`, as `HudWide()`
  does, and `CPlayerVisor::PortScanZoom` also refuses in an immersive frame.
  Its zoom lives in the projection's x/y terms, which the eye passes replace;
  its copy is the screen's centre, not the head-locked plane's rectangle; and
  it would draw the world once more per eye. The headset keeps the fork's
  per-eye scan window copy (magnified only with `vr_scan_zoom`), whose
  no-zoom size is now an early return in upstream's `ScanWindowCopySize`.
  `PortDrawScanOverlay` sets the WORLD route before the reticle. Chosen from
  the code, not tried in a headset.
- **Remastered scan icons with look to scan.** Upstream's icons (cabf1d5f,
  2f26d238, 927c896e) fade in only while the object is in the scan box and
  in sight. With look to scan on, the box is the head's single pick, so the
  icons use the gaze's wide cone instead (`VrLookToScanNearby`, the pick
  included), the objects look to scan already shows icons for; the scan
  frame still lights for the pick alone. While immersive the line-of-sight
  ray starts at the eyes (`VrHeadGaze`). The icons draw without depth, so the
  fork's extended scan shield doesn't mask them: they show across the view,
  as they show across the screen on the desktop.
- **Crosshair.** 00e775bf and e2fd8c65 make the opacity setting the
  crosshair's alpha (default 100%; the game's is 19%, drawn additively). In
  an immersive frame the crosshair sits in the world (on the cannon ray's hit
  with cannon targeting), and at full strength it would be about five times
  brighter than alpha.2's, so there the setting scales the game's alpha
  instead, as under Original experience. The idle crosshair keeps the fork's
  cannon-ray placement first; otherwise upstream's simulation-to-presented
  camera mapping (689c6cb1) replaces the fork's look-rotation correction.
- **Flamethrower end caps** (1254a316) fade unless the stream's tail
  projects near the screen's centre. With the tracked cannon the stream
  follows the controller, so the tail is measured in the stream's own frame
  (its emitter's orientation and position) through the camera's lens. Off
  the headset that frame is the camera and the result is upstream's. The
  caps are VFX custom draws, so for now this only shows on the mono image.
- **Frame pacing.** While the headset runs it paces the loop
  (`OpenXRWaitForFrameRequest`), and neither the 60 FPS cap nor upstream's
  FPS cap slider (4816f64b) applies; F1's Frame rate section says so then.
  Upstream's tick catch-up budget (2f72f9e3) applies in VR too: past
  max(2 periods, 1/30 s) of tick work in one frame, the remaining ticks are
  dropped and the game runs slow instead of spiralling. Interpolation stays
  on. f0f13299 (Immediate presentation on D3D with vsync off) changes only
  the desktop window's surface.
- **Game options** are global now (dba5bd7a), kept in the settings file's
  `game_options=` line rather than the save. `SyncGameOptions` saves them
  once they have rested 0.5 s: the pause menu's sliders set an option on
  every step, and the Quest's shared storage is slow to rewrite. It polls
  the launcher's edits first, as DrawUI's save does.
- **Sound mode.** sdk_stubs.cpp keeps the fork's `s_soundMode` (b476488f:
  stereo by default, follows `OSSetSoundMode`), which already does what
  upstream's 22ff478b (a constant stereo) wanted.
- **Memory card import.** A card the launchers left goes into the disc's
  region folder (`PortGci::CardRegion()`, EUR/Card A for a PAL disc,
  6295169e) instead of a fixed USA one. The launchers still took only USA
  1.00 then; they take PAL too since the entry above.
- **Checked, no change:** upstream's 60 Hz movement laws (e4a0af0b,
  c3153ed0, dfc6efb5, 4a6b3f04, e24874a2) leave the fork's directional
  movement alone, which sets the velocity itself with a ramp linear in time.
  The Remastered muzzle flashes, holo wipe and lock-on extend follow the
  tracked cannon (they draw in the gun view after its offset). The
  Remastered charge rumble goes to the headset through the motor callback
  (not felt yet). Every multiview rewrite anchor still matches after
  8351cb4b (`pbr_scr` declared once; it copies the per-eye clip) and
  5d289bcd (kind 35).

Known gaps in the headset (Remastered content; retail-only installs are not
affected): the mono-only Remastered particles of the 2026-10-08 entry now
also include 20c9974b (muzzle and charge flashes, the Wave Buster impact),
b2f7f58d (bombs), 64b66479 (ball glows and swooshes), 1254a316 (flamethrower
caps and lights, the ice spreader), f4f5554a (ELSC electric effects) and
df0d3652 (per-user replacements of shared retail effects). These are VFX
custom draws, which the eye passes skip, so they are invisible in the
headset. The Remastered X-ray and thermal posts reach only mono images (the
desktop, the virtual screen). Stereo frames still copy and hash the 2.7 KB
config for the eye pipeline on every pipeline switch, the part of
c3ea1cba's saving the Quest's FIFO thread misses. The Remastered icons'
line-of-sight test casts a world ray every tick for every remembered scan
entry, in every visor. PBR rows in view space (world up, the probe, the
ambient volume, the lightmap axes, the HDR light positions) are not
recomposed per eye; only draws with full per-eye uniform copies (a per-eye
screen texture matrix) would light from the mono camera's space, and none
is PBR today. Without look to scan, Remastered icons still pop in by the
body camera's screen box.

Not done, user decisions:

- **PAL in the launchers.** Decided: both launchers accept PAL, with
  region-aware card folders and Transfer (the entry above). PAL has never
  been played in the headset.
- **Vsync in VR.** Decided: ignored while the headset runs; the stored
  setting stays and applies again when it stops (the entry above).
- **Game options from transferred Dolphin saves.** Decided: options stay
  global, so a transferred save's options are replaced on first load; no
  setup note (the entry above).
- **Remastered VFX in the headset.** Draw imported PARTs through the retail
  GX path while immersive (VMAT-only looks and HDR colours are lost, and
  VMSH mesh effects with no PMDL draw nothing), or replay VFX custom draws
  per eye in aurora (larger work).
- **Pipeline compile pool on the Quest.** 4079fedc starts
  hardware_concurrency/2 workers (about 3 on a Quest 3), all behind Dawn's
  implicit device lock with the render worker and the XR pacing thread. A/B
  `MP_PIPELINE_THREADS=1` against the default through `debug.mport.env` on a
  cold room entry before capping it.
- **Multiview memo refs.** Keep the eye variants' refs in the memo, checked
  with `touch_pipeline`; measure with `MP_FRAME_STATS` on the Quest first.
- **Remastered icon line-of-sight cost.** Cast only for entries that can be
  drawn this frame (timer above 0, scan visor up).
- **PBR view-space rows.** Recompose them per eye if a PBR draw ever gets a
  per-eye screen texture matrix.
- **Crosshair settings in the launchers.** `crosshair_opacity` and
  `crosshair_color` are only in F1, which the Quest can't open.

Tested: build/vr and build/nooxr 68/68 port tests (port_version now wants
the PrimedGun version), gx_fifo_tests 247/247, the Qt launcher relinked,
and the Quest APK built (both native libraries carry the current revision;
no seed packaged). PC desktop boots to the Landing Site run clean in the VR
build with the headset off, with VR on and no OpenXR runtime (the desktop
fallback), and in the OpenXR-off build. The first start dropped 3975 GX
rows (epoch 1 to 2) and merged the seed's 2210 rows back, all ready 1.5 s
after startup. Not yet played in a headset (PC VR or Quest), and no
Remastered content was tried.

## VR: the widescreen HUD is off while the headset runs (2026-10-09)

A Quest 2 player on alpha.1 saw the radar and the visor selector off the HUD
frame, left of its left bracket, with the frame's top line stretched out. Not
a Quest 2 problem: alpha.1 defaults to `aspect=window` (the Quest's 1280x720
framebuffer is 16:9) and `hud_wide=1`, and neither test headset ran that pair
(the Quest 3 had `aspect=4:3`, the PC `hud_wide=0`). With those two lines added
to the Quest 3's ini, alpha.2 shows the same picture: the side clusters pushed
outward, the frame in misaligned strips, "ENERGY" cut to "ENERG".

The spread is a flat-screen layout. `CGuiFrame::Draw` warps the visor frame in
slices, each under a scissor in mono screen columns, while the widgets move by
a transform. In the headset the HUD is head-locked and re-projected through
each eye's frustum, so those columns no longer match where the frame lands in
the eye: the unspread middle slice keeps the brackets in place while the
radar and selectors slide off them. The head-locked HUD has no wide corners to
reach anyway, so `PortDebug::HudWide()` is false while `OpenXRIsRunning()`
(as `OriginalOverridesComfort` already does). The saved `hud_wide` is left
alone for the desktop, so Nobbie's default change (2e6e20a8) was not enough on
its own: alpha.1 players already have `hud_wide=1` in their ini. The pause
Options entry reads Off in the headset, as it does under Original experience.

Still open: below 4:3 (a portrait desktop window) the vertical spread takes the
same scissor path; it is not gated, since no headset build renders below 4:3.

## VR: directional movement, PrimedGun's left stick strafe (2026-10-08)

The directional movement settings (LEFT STICK STRAFE, MOVEMENT DIRECTION, the
deadzone, the speed and the two accelerations) were saved but not read: the
move stick walked forward and back and its sideways push turned Samus, as on
the TV. Now, with LEFT STICK STRAFE on (the default), the move stick works as
PrimedGun's `UpdateDirectionalMovement` made it:

- Outside an orbit lock, pushing it up walks toward where its controller
  points, and sideways strafes across that. MOVEMENT DIRECTION HEADSET uses
  the head's heading instead. Only the look stick turns her.
- Past the deadzone (0.25), her horizontal velocity is set along the stick at
  a speed ramping toward 14 units/s times the stick's push. The ramp starts
  from the speed she carries, no faster than that target, and climbs at 45
  units/s/s on the ground or 8 in the air. Easing the stick back drops the
  speed to the new target at once. The direction follows the stick at once,
  in the air too. Inside the deadzone the game's friction stops her.
- In an orbit lock the stick is the game's orbit strafe again. In a grapple
  its X turns the swing again, as with the setting off. With the snap turn on
  nothing else could turn it: the look stick only snaps, and a snap waits for
  the grapple to end. PrimedGun's lock layout, which L held on the grapple
  point gave it, did the same. With the off hand at the head (the visor
  gesture) nothing walks, whichever stick moves.
  The jump stays the game's, and the stick's up still reaches the pad, since
  the jump's arc reads it.

PrimedGun wrote the player's velocity in memory at the end of each frame, over
the game's own walk along the body. Here `CPlayer::ComputeMovement` leaves out
the stick's walk force and sets the velocity itself during the tick, so Samus
moves at exactly the ramp's speed, with no walk along the body under it.
`vr_pad.cpp` reads the stick along the heading once per frame and takes the
move stick's X off the pad's turn. `VrDirectionalMove` runs the ramp in the
tick, from the speed she carries out of the last one, and starts it again
after any tick it did not run (`CStateManager::GetUpdateFrameIndex`).

The heading is where the controller's aim pose points, levelled, in the
tracking space. That space's forward is the body's forward (the eyes and the
cannon are placed from it with no yaw of their own). It is exact however the
controller is pitched or rolled. Past about 72 degrees up or down the aim has
no heading left, so the controller's top takes over, all of it when vertical.
PrimedGun took a yaw angle out of the quaternion instead, which drifts once
the controller is pitched: aimed 45 degrees down with a 30-degree heading, it
walked 22 degrees off forward.

The gate is the snap turn's, now `CPlayer::PortVrPlayerSteers`: first person,
unmorphed, no lock, nothing disabling the input or freezing the controls, no
cinematic, no mouse aim. It also leaves out the debug free camera now, for
the snap turn too. Header-only maths in `platform/include/vr/vr_directional_move.h`
(test `port_vr_directional_move_tests`); F1 VR tab "Movement" section with a
live readout. Both launchers' movement keys lost their "not active yet" tag.

build/vr and build/nooxr: 64/64 port tests. Desktop Landing Site boot with
VR off is clean. Tried in the headset: walking, strafing and turning a grapple
swing with the snap turn on.

## VR: the controllers keep working when the desktop window loses focus (2026-10-08)

On PC, the headset controllers' buttons and sticks did nothing once the game's
desktop window lost focus (another window clicked, alt-tab, a SteamVR or
Virtual Desktop window brought up). Two gates dropped them:

- `CDolphinController::ReadDevices` zeroes every pad port while
  `SDL_GetKeyboardFocus()` is null (`docs/NATIVE_PORT.md`). That cleared the
  PrimedGun pad, which reaches port 0 through `PADSetVirtualStatus`.
- SDL ignores joystick presses while no window of ours has keyboard focus,
  virtual joysticks included, because the port sets
  `allowJoystickBackgroundEvents = false`. That froze Gamepad mode's
  "OpenXR Controllers" joystick.

The player in the headset cannot see the desktop window to click back into
it, so a running session with input focus from the runtime now counts as
focus. `OpenXRApplyControllerState` (game thread, every frame) records it for
`OpenXRHeadsetHasInputFocus` and turns SDL's background joystick events on
while it holds (`aurora_set_background_input`), off again when the session
ends or loses focus. `ReadDevices` ORs it into `inputFocused`, as it already
does for the console. While the headset has focus a desktop pad also reaches
the game with the window unfocused. The keyboard does not, because SDL resets
it on focus loss. With VR off nothing changes.

build/vr and build/nooxr: 63/63 port tests.

## VR: the lock turns the camera again unless NO CAMERA TURN ON LOCK (2026-10-08)

Look to lock-on and look to grapple kept the body's facing during a lock the
head picked, as a scan lock does. In the headset that made boss fights
impossible: the boss leaves the view as soon as strafing circles it, and the
lock cannot turn the body while L is held.

Picking and facing are now separate settings. `vr_look_lock_no_camera_turn`
(off by default) holds the facing during such a lock, as before. Off, the
head still picks the target, and the lock then turns Samus and the camera to
it as on the TV (`UpdateOrbitOrientation`, `CFirstPersonCamera`, and
`ValidateCurrentOrbitTargetId`'s look-angle test all run as in the game).
`VrLookHoldsFacing` reads the setting only for these locks; look to scan
still always keeps the facing. The setting is in the F1 VR tab's "Look
targeting" section and on the VR menu's CONFIG tab as NO CAMERA TURN ON LOCK,
after LOOK TO GRAPPLE. That row gives the Quest's CONFIG tab a third page,
holding RESET CONFIG.

`port_vr_menu_tests` checks the row, its default, the switch and RESET CONFIG.
build/vr and build/nooxr: 63/63 port tests.

## Merged upstream port 710e4f8c (2026-10-08)

Upstream's 170 commits since b02f932b (2026-10-07 20:36 to 2026-10-08 13:13):
mostly Remastered material work (PBR kinds 21-34, tangent frames, detail and
macro normal maps, wind sway, room point and spot lights, exact sRGB output,
bloom after the grade), Remastered HUD pictures, the built-in randomizer,
turbo fire, the Original experience toggle, a release update check, custom
Vulkan drivers on Android phones (adrenotools), the Adreno shader fix, a
whole-game initial pipeline cache with a compilation toast, and leak fixes
(front-end movie textures, 068db40e; Remastered room data at world teardown,
8bcdc039). Backup of the branch before the merge:
`backup/OpenXR-before-upstream-merge-2026-10-08`. Eleven files conflicted;
upstream's code was also checked against the fork where git merged silently.

- **FIFO command IDs (again).** Upstream's GX_AURORA_SET_HUD_SAMPLE
  (4d078a28), PORT_ROOM_LIGHTS (1d2f3b24, 2bb921da) and PORT_PARTICLE_FOG
  (95a91688) took 0x68-0x6A, ours since the last merge, and room lights is
  sent on every world draw, so the FIFO would have desynced on the first
  in-game frame. Ours are now 0xF000-0xF005, in a block of their own
  (`PRIMEDGUN_AURORA_SUBCMD_FIRST..LAST` = 0xF000-0xF0FF in GXAurora.h) that
  upstream's numbering does not reach. A duplicate now fails the build: a
  static_assert over every subcommand handle_aurora dispatches and another
  that keeps ours in the block (command_processor.cpp), plus a
  configure-time scan of every `#define` in GXAurora.h
  (extern/aurora/CMakeLists.txt).
- **ShaderConfig.** Upstream's fields keep upstream's offsets (bytes 0-9,
  pinned by offsetof static_asserts in gx.hpp), so the rows of upstream's
  bundled pipeline seed decode to the same configs here. Ours moved to bytes
  10-11: currentPnMtx, then a bitfield with multiview, mapBatch, mapCull and
  nativeVertices. GXPipelineConfigVersion stays 15 (the port_pipeline_seed
  test checks it), so rows that 2.0.0-alpha.1 cached read back as other
  configs. pipeline_cache.cpp drops every GX row once, before the seed is
  merged, keyed by SQLite's `user_version` (`PortGxLayoutEpoch` = 1). Raise
  it whenever our ShaderConfig bytes move without a version bump. Running
  alpha.1 again afterwards writes old-layout rows the purge no longer sees:
  delete pipeline_cache.db then.
- **De-indexed vertices against upstream's bind pose.** Upstream reads a
  skinned model's bind pose through GX_VA_TEX7 by the vertex's position
  index (bind_pos_active, the pbrBindPos fetch). A de-indexed record holds
  the position itself, so both are off under de-indexing and the shader
  falls back to its view-space height fade.
- **Multiview rewrite.** Upstream's `textureLoad` on GX textures goes through
  a new `mvLoad` helper like `textureSample` does. The module-scope
  volumetric fog helpers (`vf_*`, emitted before vs_main) read `ubuf`, which
  the multiview and eye-clip rewrites rename, so every fogged draw's eye
  pipeline failed to compile (a gap since the volfog came in with the last
  merge): they now read the mono uniform or the first eye copy.
- **Sun shadow casters from the geometry cache.** vs_shadow now declares the
  native vertex inputs it reads, and gfx/shadow.cpp binds the geometry
  buffer's group, its vertex buffer and 32-bit indices for cached casters
  (pre-existing with Remastered sun shadows). Still open, in upstream too: a
  caster is a copy of the draw taken before strip or surface merging, so it
  casts only the first piece of a merged run.
- **Bloom and grade in the headset.** The post process's in-pass composite
  made the eye passes clear the world (eye passes run neither encoder tasks
  nor custom draws). Immersive frames now skip bloom and grade; they keep the
  exposure measurement only when the mono image is drawn anyway (not on the
  Quest, nor with a desktop mirror showing the eyes), since the break would
  bring back a whole mono render.
- **Quest build.** No custom Vulkan drivers: the OpenXR runtime creates the
  device, and linkernsbypass patches the dynamic linker from a load-time
  constructor. adrenotools is linked only into Android builds without
  OpenXR (`MP_CUSTOM_GPU_DRIVERS`), elsewhere port_gpu_driver is stubs. The
  Adreno shader fix's Auto, which upstream turned on for every Adreno 7xx,
  means Off on the Quest until an A/B on the headset shows the clamp is
  image-identical and not slower (`MP_STORAGE_CLAMP=1` through
  debug.mport.env). The APK does not ship upstream's seed: its rows are the
  phone's and desktop's mono configs, mostly indexed, which the headset never
  asks for, at ~2249 background compiles per start. (Since 2026-10-11 the
  APK ships PrimedGun's own seed, `assets/primedgun_pipeline_cache.db`, and
  no longer reads `quest/assets/`: see "PrimedGun's own shader list".) No pointer
  capture on the Quest (a98aa72c is for phones' navigation bars).
- **Update check.** Upstream's asks Odrannnn/MetroidPrimePort about
  upstream's versionName, so it would point PrimedGun players at the flat
  port: it is off (ApplyUpdateCheck), and F1's Updates section links to
  PrimedGun's releases. The check itself stays in the tree for small merges.
- **Version.** The build info also carries `MP_PRIMEDGUN_VERSION`, read from
  launcher/CMakeLists.txt's `set(PRIMEDGUN_LAUNCHER_VERSION "...")` (keep
  that form). Since the bc73f39f merge the generated port_build_info.cpp
  defines it as `kMpPrimedGunVersion`, and platform/include/port_build_info.h
  names the macro. --version, the log header and F1 About show "PrimedGun x
  (native port y), build z"; MP_BUILD_VERSION stays upstream's.
- **Original experience.** While the headset runs it leaves the helmet and
  the frame, actor, pose and particle interpolation to their own settings
  (the helmet is head-locked in VR and the headset presents above 60 Hz).
  The minimap row follows the toggle like the helmet's.

Known gaps with Remastered content in the headset (all predate this merge,
none affect retail assets): the Remastered particles, water and the
volumetric fog's full-screen apply are custom draws or encoder tasks, which
reach only the mono image; the volumetric fog's froxels follow the game
camera; refraction glass samples mipped screen copies (b5008e57) whose eye
stand-ins have one level; the probe-face capture pass is replayed per eye.
Upstream bugs seen during the merge, to report rather than diverge on:
SetStaticArraysCurrent's TEX1-TEX7 loop overwrites the skinned bind pose in
GX_VA_TEX7; GX's 2:1 copy mipmap flag now builds a mip chain for every copy;
PortRoomEnv::ProbeOverrideScope does not nest (CPlayerGun::Render and
CGrappleArm::Render); shadow casters miss merged draws (above).

Tested: build/vr and build/nooxr 63/63 port tests, gx_fifo_tests 247/247.
PC desktop boots (Landing Site, Save Station Magmoor B) run clean at 120 FPS
and log the purge (4881 rows on the dev PC). Quest 3: the first start purged
6401 rows; the Landing Site runs immersive at 90/90 FPS with no stale frames
and no shader compile failure or missed multiview anchor; Save Station Magmoor
B stays at PSS 1.19-1.28 GB with 66-86 render targets (the eye-copy fix
holds), and the native heap is ~100 MB lower without the seed's compiles.
Not yet played in a headset: PC VR (D3D12) and Remastered content.

## VR: eye copies of the fog volumes' EFB chunks filled the Quest's memory (2026-10-08)

On the Quest, after about 20 minutes of play ending in Magmoor Caverns, the
sound crackled, the image froze for up to 1.4 s at a time (pipeline compiles
took 1.5 s) and the game was gone. Android's exit record (`dumpsys activity
exit-info org.primedgun.v2`) shows a SIGKILL while in the foreground with
PSS = RSS = 3.8 GB. The kernel OOM killer had not run (`oom_kill 0`), lmkd
would have reported LOW_MEMORY, and the game's log just stops: Horizon OS
reclaimed the memory after the system had thrashed.

Metroid Prime's fog volumes copy an EFB chunk the size of the volume's
projected box into two fixed buffers, so the copy size follows the view.
Upstream's f9983a8b (2026-10-03) bounds the mono copies: `copy_tex` keeps the
16 sizes a destination wrote most recently and frees the rest. In stereo
replay every one of those copies also gets two eye-sized stand-ins
(`stereo_shadow`), and those were only freed by a sweep every 600 frames
(6.7 s at 90 Hz), long after their mono copy was gone. A headset never holds
still, so a fog room makes a new size nearly every frame. Dawn also keeps
freed memory in its pools, so each fog room raised a peak that never came back
down.

Measured on the Quest 3 with the debug console (`adb shell setprop
debug.mport.env 'MP_CONSOLE=4777 MP_LOG_COPY_TEX=1'`, `adb forward tcp:4777
tcp:4777`): warping from Transport to Phendrana Drifts South into Save Station
Magmoor B, whose two fog-volume buffers get up to 85 new sizes a second even
with the headset on a desk. With the v2.0.0-alpha.1 APK, live render targets
reached 846 (1.2 GiB) within a minute, GPU memory 1.75 GB and PSS 2.54 GB
(2.1 GB once the sweep ran). With this fix, in the same minute (1292 new mono
copies against 1327, still "4 EFB copies (4 taken per eye)"): 66-86 render
targets (at most 46 MiB), GPU memory 530-617 MB and PSS 1.33-1.42 GB flat. A
360-degree turn in 1-degree steps in the same room (812 new copies) stayed at
PSS 1.29-1.48 GB with no upward trend.

- `stereo_shadow`: every lookup or write stamps the entry with the frame, and
  `begin_frame` drops entries each frame once the mono copy is gone or has
  gone 4 frames neither written nor looked up. A stand-in that is still drawn
  is looked up each frame (the per-eye bind groups are rebuilt per epoch), so
  only stale ones go; a mono copy sampled again later without a new copy
  falls back to the mono texture in both eyes, as before its first eye copy.

Not addressed here: the pipeline compiles of up to 1.6 s on first entering
new rooms (upstream's whole-game pipeline seed, e55e8b6a, is a candidate) and
upstream's front-end movie texture fix (068db40e).

## VR: look to lock-on and look to grapple (2026-10-08)

Outside the scan visor, the L lock still picked its target the TV's way.
`CPlayer::FindBestOrbitableObject` takes the objects inside the orbit zone of
the first-person camera's screen, and in the headset that camera carries only
the body's yaw. An enemy or a grapple point the head looked at could not be
locked unless the body faced it. PrimedGun picked these targets with the
cannon's aim ray (`PickGunRayTarget`). The port now picks them with the
head's gaze, as look to scan does for the scan target.

- `vr_look_to_lock_on` (enemies and every other lockable object) and
  `vr_look_to_grapple` (grapple points), both on by default, each hand their
  kind of target to the head. They are in the F1 VR tab's "Look targeting"
  section and on the VR menu's CONFIG tab after LOOK TO SCAN. The launchers
  do not show them, as they do not show look to scan.
- `platform/vr/vr_look_scan.cpp` measures the `kMT_Orbit` objects around the
  gaze once per tick (`VrLookTargetUpdate`, from `CPlayer::UpdateOrbitInput`).
  It uses look to scan's measures, target cone and score; a grapple point gets
  PrimedGun's 1.3 times wider cone (`LookScan::LockConePerp`). Reach and radius
  are look to scan's (`vr_gun_targeting_distance`, `vr_gun_targeting_radius`).
  Objects without the target distance test (bosses) are measured 1.75 times
  further, as PrimedGun's gun ray did.
- The game's rules still apply: `ValidateOrbitTargetId`, the orbit target
  distance, line of sight, and never the current target. A grapple point also
  needs the Grapple Beam, the orbit distance, and for a swing-locked point the
  player in its swing plane (`FindBestOrbitableObject`'s rules).
- `CPlayer::FindOrbitTargetId` returns the head's pick. When the head picks
  nothing, the screen box's choice stands if it is of a kind the head does not
  pick (a grapple point ahead of the body with look to grapple off, say).
- During a lock the head picked, the body keeps its facing, as during a scan
  lock (`VrLookHoldsFacing`, formerly `VrLookToScanHoldsFacing`). The camera
  and Samus do not turn to the target, a turn under way stops (nothing damps it
  during a lock), and `ValidateCurrentOrbitTargetId` skips its look-angle
  test. Strafing still circles the target, since `ComputeDash` works from the
  orbit point. The grapple's pull and swing still set Samus's facing.

The look-angle test was also latent in a scan lock. A scan lock that started
with the target dead ahead set `x374_orbitLockEstablished`, and could then
break once strafing took the body's facing more than the orbit angle off the
target.

`port_vr_look_scan_tests` checks the cone, `port_vr_menu_tests` the rows, the
switches and RESET CONFIG. build/vr and build/nooxr: 59/59 port tests.
Confirmed in the headset.

## VR: the snap turn (2026-10-08)

The SNAP TURN setting used to switch off smooth turning on the look stick and
nothing more; SNAP TURN ANGLE was saved but not read. Now, with SNAP TURN on,
a flick of the look stick turns Samus by the angle at once, as PrimedGun's
`UpdateSnapTurn` did:

- The flick counts past 0.72 on the stick's x, and the stick has to come back
  under 0.32 before the next one. Two snaps are at least eight game frames
  (0.133 s) apart.
- A flick made while the stick's controller is at the head (the visor
  gesture's zone) never counts, even once the hand leaves with the stick still
  pushed. A flick made while Samus cannot turn (menu, map, cinematic, morph
  ball, visor change) is used up rather than kept.
- The angle is clamped to PrimedGun's 30-90 degrees.

`platform/include/vr/vr_snap_turn.h` holds the tracker (test
`port_vr_snap_turn_tests`). `vr_pad.cpp` feeds it before the visor gesture
zeroes that stick. `CPlayer::PortVrSnapTurn`, from `CPlayer::Think`, applies
the turn with the touch look's guards plus no orbit lock or grapple, since
there the game sets the facing. PrimedGun rotated the player's transform in
memory; here `SetTransform` does it during the tick.

Two things would otherwise sweep where PrimedGun jumped:
- the frame blend: `CCameraManager::PortCutNextUpdate` makes the next camera
  update a cut; a turn under 45 degrees used to blend across one tick;
- the cannon's 0.24 smoothing, in world space: `VrResetCannonSmoothing` drops
  it, as PrimedGun's snap did.

One difference from PrimedGun: it read the right controller's stick whatever
the stick layout, so with the sticks swapped its snap turn sat on the movement
stick. Here it is the look stick, the one smooth turning reads; the default
layout behaves the same.

## Renderer: a lean texture bind group for plain GX draws (2026-10-07)

After the upstream merge, the Chozo plaza encoded in 2.33-2.50 ms on the
Quest's render worker against 2.0-2.2 ms before, and the FIFO's bind-group
stage took 0.68 ms against 0.62. Upstream's PBR, volumetric fog, shadow and
lightmap work had grown GX group 2 from 23 to 27 bindings, and every draw
bound all of them; Dawn tracks each texture of a bind group every time one is
set.

A GX shader without PBR or volumetric fog declares nothing past the GX
textures (bindings 0-15), so such draws now take a Lean layout of those 16
entries (`gx::TextureLayout`, `texture_layout`): its own bind group layouts
(mono and multiview), pipeline layouts and empty groups, beside the Full and
shadow-receiver ones. A draw without a group of its own inherits the bound
group only in its pipeline's layout; otherwise the encoder puts that layout's
empty group back (`gfx::bind_gx_textures`). The choice is a pure function of
the ShaderConfig, so the pipeline cache stays valid. `build_pipeline` checks
that it never gets a null layout: Dawn would infer one from the shader and
the draws would come out as garbage, not as an error.

Measured at the plaza (72 Hz, scale 0.85), the lean build against the merge
build interleaved in one sitting, memory clock mostly 2092 MHz: encode 1.74 /
1.84 ms against 2.35 / 2.36, the FIFO's bind-group stage 0.58 against 0.68,
72 / 71 FPS with 0.5-1.4 stale frames a second against 72 / 69 with 1.2-3.7.
On the PC (D3D12, windowed), encode 0.46 against 0.72 ms and submit 0.42
against 0.54. The image is unchanged on both. (A Quest shot taken with the
controllers asleep shows the arm cannon across the view: the cannon's default
pose, not a rendering fault.)

Upstream's draw tags (GX_AURORA_SET_DRAW_TAG, two FIFO commands per model
surface) have a toggle, `draw_tags` (F1 > Debug > Rendering, and DRAW TAGS on
the VR menu's DEBUG tab). Off saves only 0.05-0.1 ms of FIFO time, so they
stay on by default.

Measuring notes. The Quest's memory clock (VrApi `Mem=`) ranged from 1555 to
3196 MHz across sessions and moved every memory-bound stage (the FIFO's
copies and de-indexing, encoding) by 10-30 %: most of the "merge regression"
below was that, the rest the bigger bind groups. Compare builds interleaved in
one sitting and record `Mem=`. The MP_FRAME_STATS milestone lines now carry
the game thread's phases (update, world draw, HUD draw). Two switches of a
first A/B never reached the game: the Quest activity forwards only the `MP_*`
names in `PrimedGunVrActivity.TEST_ENVIRONMENT`. `MP_DAWN_ENABLE` and
`MP_DAWN_DISABLE` are forwarded now, so `--es MP_DAWN_DISABLE skip_validation`
runs the Quest with Dawn validation on.

## Merged upstream port b02f932b (2026-10-07)

This merge brings in upstream's 552 commits since the last merge (136ceb5c,
2026-10-03). Among them is upstream's fix for the CSfxManager stack overflow:
71 or 72 live sounds, for example a swarm dying with its pickups, aborted
the Quest build. Upstream also built several things in the same places we
had, so these are reconciled rather than doubled:

- **FIFO command IDs.** Our GX_AURORA_STEREO_DRAW_ROUTE, STEREO_HEAD_LOCKED_PLANE,
  STEREO_SCREEN_TEX_MTX, MAP_BATCH, CALL_CACHED_DL and FREE_GEOMETRY_SET
  (0x50-0x55) had the same numbers as upstream's new commands. The processor's
  if-chain sent one side's commands to the other's handler: the first Quest
  run crashed reading a cached display list's address from a draw tag. Ours
  then moved to 0x68-0x6D, after upstream's last ID (0x67), which upstream
  reached the next day: they now live in a block of their own (merge of
  2026-10-08 below).
- **Texture group cache.** Upstream's bind_texture_group and our
  bind_gx_textures both remembered group 2. Ours is kept, with upstream's
  rule: a draw without textures doesn't inherit a shadow receiver's group
  (its own layout). The empty group, or the multiview one in a multiview pass,
  goes back instead. RmlUi still calls forget_texture_group.
- **Immediate data.** Upstream's draw serial (the drawid view) and our
  multiview eye mask both took the one spare u32 of DrawImmediateData, which
  must stay 64 bytes. The serial keeps bits 0-23 and the eye mask takes bit 31
  (set_eye_mask). The multiview shader rewrite reads `imm.serial >> 31u`.
- **ShaderConfig.** Our multiview, map batch and map cull bits fill the
  first bitfield byte. Upstream's drawId and shadow bits get a byte of their
  own. Our currentPnMtx and nativeVertices follow upstream's four new bytes,
  so the header is 12 bytes and the struct still has no padding. (Moved again
  by the 2026-10-08 merge so upstream's bytes keep upstream's offsets.)
- **Multiview layouts.** The multiview texture group layout is now built from
  the same entries as the mono one, with only the GX textures as 2D arrays.
  It therefore has upstream's lightmap, BRDF table and volumetric fog
  bindings, and a shadow receiver variant. The shader rewrite turns only
  `tex0`-`tex7` into arrays: the BRDF table stays 2D. Stereo variants are
  built without vs_shadow, because the shadow map pass draws mono.
- **Overflow guards.** Both sides made a full frame buffer drop a draw
  instead of aborting, and both stay. Upstream's OverflowRange covers every
  push. Our staging_room checks cover the strip-merge path, which writes
  into the staging directly. push_uniform keeps room for two uniforms (a
  multiview eye pair).
- **Store discards.** Upstream's discard_dead_stores applies to the mono
  pass. Eye and multiview passes always store their colour, because the
  multiview attachment has no resolve target. They mirror the mono pass's
  depth store.
- **Resident display lists** (GXPortRetainResident, room geometry mods) hold
  raw indexed vertices. With CPU de-indexing on (the VR default), they are
  processed as if sent.
- **Crash handler.** Upstream's PortCrash, which also covers Android and Linux
  and the hang watchdog, replaces our Windows-only crash_handler.cpp. The one
  feature lost is MP_CRASH_FULL_DUMP.
- **Kept from our side:** spring ball and hide helmet on by default, the
  anisotropy of 4 on the Quest, and the VR page in upstream's new F1 layout.

Validation: 405 aurora tests and 58 port tests pass. The PC VR,
desktop-without-OpenXR and Quest builds compile. On the Quest 3, the Chozo
plaza draws the same image as before the merge (722 draws, 0 errors,
0 dropped draws).

At 72 Hz and scale 0.85, the merged build first measured 70 FPS with about 2
stale frames a second at the plaza, against 71-72 FPS before, with the FIFO
thread 0.2 ms and encoding 0.15 ms slower. See the lean texture bind group
entry above: most of that was the headset's memory clock, the rest the bigger
texture bind groups, and both are resolved.

An older build run after this one recompiles shaders on a background thread
for the whole session. Upstream moved dawn_cache.db to schema 3, with blob
checksums, and the old build's cache fails against it. The busy thread
holds the CPU clock at 2208 MHz, so its FIFO numbers look 1 ms better than
they are.

## Ice beam shell spiked to infinity: averaged normals read big-endian (2026-10-07)

Freezing an enemy with the ice beam sometimes drew its ice shell as long
streaks shooting out of the body to infinity, all parallel to the shot. Space
pirates showed it most. PC and Quest both had it; the console does not.

The frozen shell is the character's ice model drawn through
`CVertexMorphEffect`, which bulges the shell along the shot's direction. On
its first draw after a freeze it picks the vertices whose normal faces the
shot and gives each a weight from that normal. The normals come from
`CSkinnedModelWithAvgNormals`, which groups the ice model's vertices by
position and averages their normals. That constructor read the model's
position and normal arrays as native floats. The port keeps those arrays as
the file stores them, big-endian (`CSkinRules::PortBuildPointsAndNormals`
swaps each float as it skins, and `CCubeModel::SetSkinningArraysCurrent` says
so), so every value was a byte-swapped float: mostly denormals and zeros, a
few huge. Distinct positions then compared equal within `FLT_EPSILON` and were
grouped together, and the summed normals normalised to 0/0 or x/0. A NaN
normal drops its vertex from the effect; an infinite one gives an infinite
weight, and the vertex is pushed to infinity along the shot. That is the
streak.

Measured at the Phazon Mines save station (slot 2 save state) with a
temporary count at load: one 134-vertex ice model had 101 of its averaged
normals not of unit length and 65 position groups; another, 371 vertices, had
261 bad and 274 groups. With the fix every averaged normal is unit length and
each vertex has its own position group (134 of 134, 371 of 371).

- `CSkinnedModelWithAvgNormals`: under `TARGET_PC`, swap the positions and
  normals into native vectors once and average those. The console path is
  unchanged.
- `CAnimData`: the constructor and `SubstituteModelData` accumulate
  `x108_aabb`, the fallback bounding box of a character with no
  per-animation boxes, from the same raw position array. Same swap.
- Since upstream's NBT normals (ff4aa620, 7ecee577: N, B, T and sometimes a
  second B, T per entry), the swap reads each vertex's N at `NormalVecs()`
  vectors per entry, and `nativeNormals` keeps one vector per vertex.
- Superseded since the bc73f39f merge (2026-10-10): upstream fixed both
  readers itself, b4dfc433 (`NativeVectors`) and e3ad88a4
  (`PortAccumulateModelBounds`), bounded by the arrays' sizes. Both files
  are now upstream's and the fork's loops and `PortReadBigVector` are gone.
  Take upstream's versions on merges and never add a second swap.

Confirmed in the headset by the user: no more spiking ice. 42/42 port tests in
`build/vr` and `build/nooxr`.

## VR: the morph ball's HUD on the virtual screen (2026-10-07)

In the headset the morph ball's HUD sat at the edges of the view, half out
of sight, while the combat HUD worked. The combat HUD is drawn through a
perspective camera, so the head-locked route places it at its own angles. The
ball HUD's frame (`FRME_BallHud`) has an orthographic camera (PrimedGun's
classifier recognises it by its -3.2 left edge). An orthographic draw is
replayed unchanged in each eye, so it stretches over each eye's whole image.
Its energy bar and bomb gauges then land at the edges of the lenses, and in a
different spot in each eye because the eye frustums are asymmetric.

Aurora's reserved route `AURORA_STEREO_ROUTE_SCREEN_2D` now lays a draw's mono
picture on the virtual screen. The screen hangs `vr_screen_distance_meters`
ahead of the game camera and is `vr_screen_width_meters` wide, the same
settings as the menu and cinematic screen, with the picture's aspect. It is
Wiicompiled's "race 2D screen" (`HudScreen`): it stays in front of the
player, and the head can turn to look at its corners. Lean back and
recentring move it as they move the world.

- `stereo_replay::compose_screen_2d_projection` takes perspective draws as well
  as orthographic ones. It builds the screen point from the mono clip
  coordinates, (x * halfWidth, y * halfHeight, -distance * w, w), so the whole
  chain stays a single matrix. Depth uses the mono clip z times the eye depth
  of the screen's nearest corner. The draw's own NDC depth is therefore scaled
  by a factor of at most one. Every draw at a given point of the screen gets
  the same factor, so the layout keeps its depth order and its depth range,
  which keeps it in front of the world. A screen that faces the eye keeps the
  exact depth. A draw in a sub-viewport is remapped into the picture, and the
  remap is undone for the eye pass, which applies that viewport again.
- `aurora_set_stereo_screen_2d(width, distance, unitsPerMeter)` is read at
  frame begin. `PushVrSettingsToAurora` feeds it the screen settings and
  `vr_world_scale`. With no screen, the route draws like FULLSCREEN, as before.
- `CSamusHud::Draw` routes the ball frame and the base frame drawn with it
  (hint messages, counter) to the screen while `PortVrBallHudShown()` (the HUD
  state is `kHS_Ball`). `CInGameGuiManager::Draw` sends the minimap there too,
  so it keeps its place in the ball HUD's layout. The camera filters stay
  full-screen. The combat, scan, X-ray and thermal HUDs are unchanged.
- The stereo statistics line counts "screen 2D" draws.
- `port_vr_stereo_tests` checks the following: a screen facing the eye matches
  the head-locked plane; a perspective draw lands on the screen with its depth;
  on a turned screen, depth only shrinks, alike for every draw at a point and
  exact at the nearest corner; a sub-viewport draw keeps its place; and the
  eye uniform carries the projection. Picking the farthest corner instead of
  the nearest fails the depth check.

build/vr and build/nooxr pass 42/42 port tests, and a desktop boot to the
Landing Site runs clean. Confirmed in the headset (PSVR2, SteamVR): the ball
HUD shows on the screen, with 12 draws a frame on the route in morph ball and
none in first person.

The same headset session turned up two more things.

- **Region title cards.** On arrival in a region, a script billboard
  (`CScriptSpecialFunction` `kSF_Billboard`, which shows `TXTR_LavaBillboard`,
  `TXTR_ChozoRuinsBillboard` and the like from NoARAM.pak) sets
  `CStateManager`'s pending on-screen texture.
  `CInGameGuiManager::Draw` draws it with `CGraphics::Render2D`, which is
  orthographic, so it was stretched over each eye's image too. That draw now
  takes the screen route.
- **A message box looked like a freeze.** "Increased Pirate activity in
  Magmoor Caverns." waits for GameCube A. Because the player was still in
  first person and unmorphed, `vr_pad.cpp` kept the gameplay layout, where A
  is the weapon trigger and the controller's A does nothing. PrimedGun
  switched to its default controls through game flow hooks for the message,
  save, logbook, pause and map screens. Here
  `CInGameGuiManager::Update` tells the pad every tick whether one of its
  paused states (`kIGGS_MapScreen` to `kIGGS_PauseHUDMessage`) is the
  previous or the next state (`PortVr::VrNoteInGameMenu`), and the classic
  layout applies meanwhile. The diagnosis came from the thread stacks of the
  live process, read with dbghelp, and a capture of the mirror window. The game
  loop was running; its world pass was replaced by the pause blur and the box.

Confirmed in the headset: the Chozo Ruins title card shows on the screen (one
draw a frame on the route while it is up). The menu layout for message boxes
has not been tried on a message yet.

## Renderer: a full frame of vertices no longer aborts the game (2026-10-07)

A Quest play session crashed after a door load. The crash was a SIGABRT in
`ByteBuffer::append`, called from `push_verts` on the FIFO thread. A
virtual-screen transition had filled the frame's 5 MiB of vertex staging
(4.6 MiB used) before one large draw. That staging is mapped memory, which
cannot grow, so the append aborted.

- **Guard.** The FIFO processor now checks for room before it stages vertices
  or indices. A draw that does not fit is skipped and logged as "Frame staging
  full" (the first 20 such frames, then every 300th). New geometry-cache surfaces
  wait for a later frame when less than a quarter of the vertex staging would
  remain. `ByteBuffer::resize(0)` now keeps the capacity. Before, an empty
  append dropped it to 0, and the next append on mapped memory aborted.
- **Room.** A frame now holds at least 10 MiB of vertices
  (`MinVertexBufferSize`), so the transition fits and nothing is skipped. Mods
  with room geometry still scale from 5 MiB, so their buffers keep their
  sizes. `aurora_get_frame_buffer_scale` reports the scale it was given
  instead of inferring it from the vertex size. The cost is about 30 MiB of
  memory: 5 MiB in each of the five staging buffers and in the device buffer.

Validation: 236 FIFO tests pass, including a new one that fills a fixed
staging buffer. The 42 port tests pass. After the guard, a Quest walkthrough
through the loading zone that crashed did not crash. The log showed one draw
skipped during the transition frames; the 10 MiB floor is meant to remove
that, and the zone has not been walked through again since. Two same-sitting
5 MiB/10 MiB Quest runs at the Chozo plaza (scale 0.85, 72 Hz, 492 MHz) gave
App GPU 6.36/6.39 ms vs 6.39/6.40 ms. FIFO and encode times were equal, with
no staging warnings. App GPU varies 5.7-6.4 ms between sessions at the same
clocks, so compare builds in one sitting.

## VR: the VR menu's CONFIG and DEBUG tabs (2026-10-06)

Two tabs of the port's own join PrimedGun's six in the headset's VR menu:
CONFIG, next to LAYOUT, and DEBUG, last. Eight tabs do not fit PrimedGun's
150-pixel tabs, so each tab is as wide as its label plus 12 pixels a side. The
strip is centred in PrimedGun's.

The game's frame rate shows beside the title on every tab ("90 FPS"). For the
three seconds of SETTINGS SAVED, the notice takes its place. It
counts the game's own frames (`CGraphics::EndScene`) rather than using
`aurora_get_fps`, which counts the desktop window's presents. A Quest has no
window, so that read 0 there.

**CONFIG** holds the launcher's Port Config VR settings and the renderer
switches the F1 VR tab has. It spans two pages (three on the Quest).

| Group | Rows |
|---|---|
| Both platforms | RENDER SCALE, EYE RESOLUTION (a readout), REFRESH RATE, WORLD SCALE, DRAW THE WORLD PER EYE, REMOVE CINEMATIC BARS, SKY AT INFINITY, SPACE WARP, SCAN WINDOW ZOOM, SCREEN DISTANCE, SCREEN WIDTH, LEAN BACK, PIPELINED RENDERING, INDEXED VERTICES ON CPU, LOOK TO SCAN, LOOK TO LOCK-ON, LOOK TO GRAPPLE, NO CAMERA TURN ON LOCK, BEAM WHEEL HUD HIGHLIGHT, RESET CONFIG |
| Quest only | FOVEATION, PERFORMANCE LEVEL, PASSTHROUGH, MULTIVIEW EYES, DIRECT TO HEADSET |
| PC only | WINDOW SHOWS (the mirror) |

- EYE RESOLUTION shows the eye size the chosen scale gives (`OpenXRGetEyeResolution`).
- Choices get the value box's -/+, which stop at the ends; a click elsewhere on
  the row cycles on.
- Two rows are labelled "NEXT START": DIRECT TO HEADSET always, and FOVEATION
  when the session started without density maps.
- RESET CONFIG takes two clicks and leaves PrimedGun's settings alone.

**DEBUG** holds what of the F1 Debug tab works in the headset, plus live
readouts:
- FULL HEALTH, and GRANT EVERYTHING (two clicks). Both read "NO GAME" outside
  a game.
- INVULNERABLE, STREAMED AUDIO, MUSYX AUDIO, WRITE THE LOG TO A FILE, and XR
  DIAGNOSTICS LOG.
- Readouts: headset refresh, new frames to the headset, game frames per second,
  draws per frame. They are sampled twice a second, so the image is redrawn at
  most that often.
- The free camera and the modding tools need a pad and the desktop, and stay in
  F1.
- `PortDebug::CheatFullHealth` and `CheatGrantEverything` now hold the F1
  buttons' code, for both callers.

**Live from the menu.**
- Render scale changes reach the headset at once. `PushVrSettingsToAurora` now
  calls `OpenXRSetRenderScale`, and the backends rebuild the eyes at the new
  size.
- A changed performance level is asked for again on the pacing thread
  (`OpenXRReapplyPerformanceLevel`), not only at the next session.

**Tests.** `port_vr_menu_tests` adds the tab strip, both platforms' CONFIG rows
and pages, the steps, the choices, the readout and the reset. It also covers
DEBUG's cheats, two-press grant, switches and readouts.

## VR: PrimedGun's in-headset menu (2026-10-06)

PrimedGun's VR settings menu now opens in the headset, the way PrimedGun opened
it. The trigger is a click of the off hand's thumbstick (the left one unless
left-handed) or that hand's menu button. The other stick's click stays "SET
HEIGHT", as on the menu's own Layout page. The game keeps running, and the
controllers are withheld from it until everything is released after the menu
closes.

**The same image.** `platform/include/vr/vr_menu.h` is PrimedGun's
`PrimedGunOverlayCommon.h` raster: a 1024x512 canvas drawn on the CPU with its
5x7 bitmap font and solid rectangles that replace alpha. PrimedGun's colour
constants are kept unchanged. They read like amber hex (`0xE0FFB030`), but
PrimedGun uploaded the little-endian words into an RGBA8 swapchain, so the
headset showed `#30B0FF`. The port uploads the same bytes, so the menu is the
blue one players saw. The `?` of "ARE YOU SURE?" is still missing (the font has
no glyph for it) and the culling cone still reads "115.00".

**Placement and pointer.** The menu is a quad layer on the off hand's grip
(1.05 x 0.72 m, PrimedGun's offset), or 4 x 2 m latched 2.7 m ahead when
"DETACH VR MENU FROM HAND" is on. The cannon hand's laser (8 mm, warm yellow,
up to 8 m) and its 2 cm hit dot are two more quads. They are cut from a sprite
strip below the canvas in the same swapchain image (1024x560), so no backend
needed a new swapchain. PrimedGun laid the laser ribbon flat in the
controller's frame; here it turns about the ray to face the head, so it never
shows edge-on. The quads use straight alpha, as PrimedGun's did. The virtual
screen no longer leaves room for an in-eye panel, which nothing draws any more.

**Behaviour.** This is PrimedGun's `UpdateVrMenu`, `AdjustVrMenuSetting` and
`ActivateVrMenuSelection`:
- The row under the laser is selected.
- The trigger or A clicks. A numeric row's value box steps the value down on
  its left half and up on its right half.
- Resets, EXIT GAME and the save-state actions need a second click within six
  seconds.
- Every opening starts on LAYOUT.
- CALIBRATION and CONTROL turn pages with PREVIOUS and NEXT buttons under the
  rows, with the page number between them. This replaces PrimedGun's PAGE row
  at the top of the list (the user's request, after the first headset test).
- "LONGER HELD PRESS FOR VR MENU" (one second) and "MENU REQUIRES HAND NEAR
  HEAD" (the visor gesture's zone) work as in PrimedGun.

Changes apply live. SAVE SETTINGS writes `port_settings.ini` now; otherwise the
file is written whenever the port next saves. EXIT GAME saves and quits the way
the F1 overlay's Exit game does.

**Port mappings.**
- STATES drives `PortSaveState`. It shows 8 slots, PrimedGun's Dolphin had 10.
- LOAD NEWEST loads the slot saved last. SAVE OLDEST saves into the first empty
  slot, else the one saved longest ago.
- TEXTURES applies the launcher's cannon slots (`launcher/core/cannon_textures`,
  now linked into the game) and reloads the user texture pack.

Thirteen rows change settings the port saves but does not read yet. These are
the launcher's "not active yet" keys:
- Calibration tab: VISOR HELMET, HEIGHT PROMPT, FLOOR POSITION MARKER, HUD
  VERTICAL and HUD HORIZONTAL.
- Movement tab: LEFT STICK STRAFE, MOVEMENT DIRECTION, MOVEMENT DEADZONE,
  MOVEMENT SPEED, MOVEMENT ACCELERATION, AIR ACCELERATION and SNAP TURN ANGLE.

**Threads.**
- The XR pacing thread opens and closes the menu (`settings_panel::Controls`).
  It also places the menu and aims the laser (`OpenXRInput::PlaceMenu`), and
  publishes the hit point with a click counter, so a click survives a
  game-thread stall.
- The game thread runs the menu from `CGraphics::EndScene`
  (`PortVr::VrMenuUpdate`, `platform/vr/vr_menu.cpp`). It rasterises the image
  only when its text changes, then hands it over with
  `aurora_set_stereo_panel_image`.
- Aurora's frame worker uploads the image into the panel layer's image
  (`stereo_overlay::layer_source`), swizzled for a BGRA swapchain.

**Settings and tests.**
- The menu's own settings (`vr_vr_overlays_enabled`, `vr_vr_menu_floating`,
  `vr_vr_menu_hold_left_stick` and `vr_vr_menu_requires_head_zone`) lost their
  "not active yet" tag.
- They are also in the F1 VR tab, with "Show it in the headset now".
- `port_vr_menu_tests` covers the image's pixels and byte order, the hit boxes,
  the two-press actions, the panel, laser and dot poses, and the open/close
  rules.

**Headset result** (Quest 3, direct presentation, 32-minute session): the user
confirmed the look, the pointing, live changes and the game's input while the
menu is open. The log shows `OpenXR VR menu layer ready` and no menu errors.
The PC (D3D12) path is not tested in a headset yet.

## VR: the PrimedGun launcher on the Quest (2026-10-06)

The Quest APK now opens on PrimedGun's launcher, a 2D Horizon OS panel. The
game, `PrimedGunVrActivity`, is no longer in the library; the panel's Play
starts it. The panel is PrimedGun's Quest launcher (its Kotlin rows, layouts,
palette and strings) with the PC launcher's tabs and keys: Setup, Controller,
Calibration, Cannon Textures, Layout, Port Config and About. Settings the game
saves but does not read yet carry the same "not active yet" tag as on the PC.

**One core for both launchers.** `launcher/jni` builds `libprimedgun_launcher.so`
(`-DMP_BUILD_QUEST_LAUNCHER=ON`) from `launcher/core`. The panel therefore edits
`port_settings.ini` with the PC launcher's key table, `SettingsModel` and
line-preserving file editor. It applies cannon slots and reads `PrimedGun.ini`
with the same code. Only strings, numbers and arrays cross JNI. The library has
no SDL or Aurora.

**Game process.** The game keeps its own `:game` process.
- Play saves pending edits, re-applies a cannon slot whose files went missing,
  and starts the game.
- The tabs lock while the process lives, because the game rewrites the whole
  file as it exits. The file is read again once the process is gone.
- Stop sends a package-scoped broadcast that finishes the game, as Quit does.
  Pressing Stop again after 10 s ends the process.
- `last_error.txt` (why a start failed) is shown when the panel returns.

**Select Game** copies the picked image to `<user>/disc.iso` in a `dataSync`
foreground service. The game process cannot open the picker's document.
- The PC launcher's disc check runs on the image's first 0x8008 bytes before
  the copy. The extension is lower-cased, and a WBFS image is known by its
  magic. A WBFS image is checked by the header copy of disc slot 0, which sits
  at its second hard-disk sector.
- The copy goes to `disc.iso.part`, which must be as long as the provider says.
  It must also pass the game's own check (`QuestStorage.checkDisc`) before it
  replaces the disc in use.
- A copy's result is kept until the Setup tab has shown it.
- A `.part` left by a killed process is removed at the next start.

**Memory card transfer.** On a headset the player picks a card (`.raw`, `.gcp`,
`.gci`), a `PrimedGun.ini`, or the zip that PrimedGun's Export User Data writes.
- **From a zip:** the raw card comes first (`MemoryCardA.USA[.<blocks>].raw`), as
  the PC search ranks it. The GCI folder is used only when it holds Metroid
  Prime saves. Entry names without the UTF-8 flag are read as Latin-1.
- **The hand-over:** the panel cannot read a raw card, because `port_gci.cpp`
  uses Aurora's card code, which is built on SDL.
  - The panel copies a set into `primedgun/pending_import.tmp` and renames it
    to `pending_import`.
  - At boot, before the card mounts, `PortGci::ImportPending` claims the folder
    by renaming it to `pending_import.claimed`. The import reads only that
    claimed set. A set staged meanwhile waits for the next start.
  - The `.gci` files form one save set, in any case of extension; each raw image
    is one set too.
  - An imported claim is renamed to `.done` before it is deleted. A failed
    cleanup therefore never re-imports old saves over newer progress. A claim
    left by a crash is taken up again.
  - The import writes `primedgun/import_report.txt`, which the panel shows.
- **Staging** runs at process level, like the disc copy. Play is refused until
  it ends.
- **Old settings** become unsaved edits, as on the PC. They are saved at once
  if the panel is no longer in front.

**Port Config on the Quest** leaves out VR on/off, the mirror, fullscreen and
VSync. It adds the refresh rate, the performance level, passthrough,
foveation, and the renderer switches the PC reaches through F1 (multiview,
direct presentation, pipelined rendering, indexed vertices, `[xr-diag]`).

**Game fix found on the way.** `vr_passthrough` never reached the OpenXR session.
Its copy was taken when the session object was built, which can be before the
file's line is read, and nothing called `OpenXRSetPassthrough`.
`PushVrSettingsToAurora` now passes it on with the refresh rate and lean-back.

Validation:
- **Review.** Three rounds of review, each finding checked by an independent
  skeptic. They found 26 defects, all fixed here: a recursion crash in the
  Setup tab, the passthrough setting, the zip card priority, a disc copy that
  could replace a good disc, the hand-over's atomicity and others.
- **PC tests.** build/vr passes 41/41 port tests, with new cases for the
  hand-over (A and B together, `.GCI`, an unfinished claim) and for WBFS.
- **Core tests on the headset.** `port_launcher_tests`, cross-compiled with the
  NDK, passes on a Quest 3.
- **Quest 3, driven over adb.**
  - All seven tabs open.
  - The "not active yet" tags match the key table.
  - Save writes only the changed key into the VR block.
  - Cannon Slot 1 and Default apply.
  - Play then boots the game, which imports a staged card through the claim.
  - The panel brought forward is locked; Stop ends the game in about 1 s and the
    panel unlocks.
- **Not tested on the headset.** Select Game and Transfer open the system file
  picker, which adb cannot drive.

## Renderer: native vertex input experiment (2026-10-06)

Native vertex input makes supported resident world geometry use the GPU's
vertex-input stage instead of loading and decoding its attributes from a
storage buffer in the vertex shader. It is on by default for play testing;
`MP_NATIVE_VERTICES=0` (also a Quest launch extra) keeps the storage path.
Wider-area and Quest 2 validation are still pending.

The geometry cache converts numeric components to little-endian once on a
miss. Attribute offsets, aligned record stride, absolute indices, surface
batching and draw order stay the same. Native float/integer formats and RGBA8
colours preserve the existing fixed-point scaling. Matrix-index bytes are
extracted from aligned integer attributes. Unsupported layouts (including NBT
and packed colours) retain the resident storage path; dynamic geometry, lines
and the map batch retain their existing paths. Cache keys distinguish the two
encodings. Mono, per-eye and multiview pipelines all support native input.

Validation: Windows and Quest builds, 235 FIFO tests, 19 renderer tests and
41 port tests pass. A desktop D3D12 Chozo run exercised 37-38 native draws per
steady frame without shader validation errors. The installed Quest 3 build
passed a visual check in both eyes at the saved Chozo plaza. Same-APK
off/on/off/on runs at scale 0.85 and 599 MHz averaged **9.60 ms -> 5.12 ms App
GPU time (46.6% less)**, with the same 715 draws (600 world); 515 world draws
used native input. Vertex instructions fell about 52% and the reported vertex
fetch stall metric fell from 67.8% to 33.3%. All runs sustained 72 Hz.
Detailed logs, matched CPU/memory-clock subsets and screenshots are described
in `docs/CHOZO_PERFORMANCE.md`. Quest 2 and area transitions remain untested.
Temporary device overrides were restored.

## VR: fixed foveated rendering on the Quest (2026-10-06)

The Quest's GPU shades every pixel of each eye at full rate although the
headset's lenses blur the periphery. Wiicompiled VR shipped fixed foveated
rendering for the same renderer, and that design is ported here.

**Not `XR_FB_foveation`.** The runtime's density maps only shape render passes
that draw into its swapchain images, and the eyes are drawn into Aurora's own
targets and then blitted (direct presentation) or copied (AHardwareBuffer
bridge) into the swapchain. So the map has to go on Aurora's eye passes, which
stock Dawn cannot do.

- **Dawn patch** (`quest/dawn/aurora_fdm.{h,inc}`, applied by `apply.py`;
  `extern/aurora/include/aurora/dawn_fdm_abi.h` is the C ABI, version 2):
  `VK_EXT_fragment_density_map` on Dawn's dynamic rendering path. Aurora
  uploads an immutable RG8 map (raw `VkImage`, `FRAGMENT_DENSITY_MAP_OPTIMAL`,
  read by the driver on the CPU when the pass is recorded, so it is usable only
  once its upload has completed) and binds it to a texture view;
  `RecordBeginDynamicRenderPass` chains the bound map into every pass whose
  first colour attachment is that view. The extension is requested before the
  device is created and then flags every render pipeline
  (`VK_PIPELINE_CREATE_RENDERING_FRAGMENT_DENSITY_MAP_ATTACHMENT_BIT_EXT`), so
  the choice is made per launch and the first launch with it on recompiles the
  pipeline cache once. Version 2 adds layered maps: under multiview the eye
  pass renders both eyes into one two-layer array view, and Vulkan takes a
  density map with one layer per view (layer = view index).
- **Aurora**: `lib/webgpu/fdm.{hpp,cpp}` wraps the ABI (stubs on every other
  Dawn; the Quest build checks `AuroraDawnFdmVersion()` at runtime);
  `lib/gfx/foveation.hpp` builds the map (Wiicompiled's rings: Low full within
  30 degrees of the eye's forward direction and 2x2 beyond, Medium 25 / 40,
  High 18 / 34; densities 255, 127 and 63 so a half cannot round back to one
  pixel; each eye's map is centred on its own asymmetric frustum, towards the
  nose); `lib/gfx/stereo_foveation.{hpp,cpp}` owns the per-target state: a
  second, render-attachment-only view of the eye targets (an explicit
  descriptor, since Dawn hands back the same object for every default view),
  the bound map, and a key of size, level and the four tangents per eye in
  hundredths. A new map replaces the bound one only once uploaded, so a live
  level change never shows an unfoveated frame. `stereo_host::begin_frame`
  prepares it after the targets; `stereo_seal_pass` makes the eye pass render
  through the foveated view (the multiview array view, or one per eye) while
  the copies taken from an eye keep the eye's own view
  (`StereoEyePass::copySourceView`). Every replayed eye pass of an immersive
  frame is foveated, splits included: Wiicompiled's "single render pass only"
  rule cannot be applied here because passes are sealed and handed to the
  render worker while the frame is still being recorded, and on Adreno a
  world-sized eye pass is binned anyway, so a load under a density map reads
  the same full-resolution tiles as one without. The virtual screen (menus,
  cinematics), the blit, the mirror and the EFB copies are never foveated.
  The targets release the maps before they are recreated (a binding keeps its
  view, and so the old texture, alive).
- **Setting** `vr_foveation` (`off`, `low`, `medium`, `high`; default `off`, see
  the measurement below; the desktop has no path for it): F1 VR tab
  "Foveated rendering (Quest)" (never disabled: a session started with it off
  has no maps, yet the level chosen is the next start's), launcher Port Config,
  `MP_FOVEATION=<level>` for one run (also an `am start --es` extra). Off to a
  level takes a restart; between levels and back to off it is live.
  `aurora_get_stereo_foveation` / `aurora_stereo_foveation_available` report it.
- **Logs**: "Fragment density maps: enabled, AxB to CxD pixels per texel, using
  32" at device creation (or why they are off), "Eye foveation low: 45x47
  density map x2, 32 pixels per texel, for the 1428x1496 eyes" per rebuild, and
  the `stereo frame:` statistics line counts the foveated passes. The `Fov=`
  field of Meta's `VrApi` logcat line reports the runtime's own foveation and
  stays 0: it is not an indicator here.
- **Measured** (Quest 3, Chozo plaza save state, `docs/CHOZO_PERFORMANCE.md`
  "Fixed foveated rendering"): the maps cost GPU time and save none. At
  599 MHz, App GPU 9.7 ms off, 9.9 with the device extension and pipeline flag
  alone, 10.2 with one shared map, 10.4 with the per-eye two-layer map; at
  render scale 1.25, 11.4 off against 12.1 / 12.2 / 11.9 for low / medium /
  high. Wiicompiled measured 8 to 22 % savings at 1.3 on Mario Kart; Prime's
  eye pass is bound by per-draw vertex fetch and binning, not fragment
  shading, and a map on a non-subsampled image still stores full tiles. The
  High screenshot (`build/foveation/quest_fov_high.jpg`) shows the coarse
  shading really applied (4x4 blocks on the visor frame and the walls, sharp
  centre), so the mechanism works; there is no pixel work to save here. Hence
  the default `off`; the setting stays for fill-heavy areas (water, fog, heat,
  snow), to be measured the same way. Diagnostics for that: `MP_FDM_DEVICE=1`
  gives the device the extension with the level off, `MP_FOVEATION_LAYERS=1`
  binds one shared map (each texel the finer of the two eyes') instead of the
  per-eye layers; both are accepted as launch extras.
- Tests: `extern/aurora/tests/foveation_test.cpp` (`foveation_tests`, the map
  generator at the port's eye size), the launcher's default row. Verified on
  the headset: the patched Dawn rebuilt (`quest/Build-Quest.ps1`), the log
  lines above, screenshots at low / high / off, no Vulkan or WebGPU errors.

## VR: the beam wheel's hover lights the HUD's beam box (2026-10-04)

PrimedGun showed its beam wheel (hold the weapon hand's B, point the cannon up,
right, down or left) on a panel of its own: four PNG icons floating in front of
the controller with an orange frame around the hovered one. The port has had
the wheel itself since the pad synthesis was lifted (`platform/vr/vr_pad.cpp`
tracks the hovered beam in `VrPadState::weapon_selected`), but nothing showed
the hover: the player released B blind and watched the HUD flash afterwards.

With source access the HUD's own beam menu does the job. `CHudVisorBeamMenu`
already draws the four beam boxes (`model_beamloz*` / `model_beamicon*`) and
recolours them every tick from the GuiColors tweak: the active grey (0.66) for
the current beam's icon, the inactive grey (0.56) for the others, and a
translucent dark blue for the current beam's lozenge. Those colours modulate
the models, so the game's own select flash (`kAP_SelectFlash`, alternating the
two greys on the pending beam) is the brightest the boxes ever get in retail.

- `PortVr::VrBeamWheelHoverBeam()` (`platform/vr/vr_view.cpp`) turns the pad's
  hover into `CPlayerState::EBeamId` (the wheel counts PrimedGun's way, Power /
  Wave / Ice / Plasma; the game puts Ice before Wave), or -1 when the wheel is
  closed, nothing is hovered, the controllers are not in gameplay, or the
  setting is off.
- `CSamusHud::UpdateVisorAndBeamMenus` hands it to the beam menu
  (`PortVrSetHighlight`), and `CHudVisorBeamMenu::Update` sets that item's icon
  and lozenge to white after the phase's colours, so the hovered box reads as a
  clear step brighter than everything else, selected beam included. A beam the
  player does not own yet is left alone (its icon is invisible anyway). The
  highlight lasts exactly as long as the hover: every phase that follows
  rewrites the colours.
- Setting `vr_beam_wheel_hud_highlight` (default on): F1 VR tab, Controls
  (with a live "Beam wheel: open / hover: Ice" readout), launcher Controller
  tab, Reset Controller list, `tests/port_launcher.cpp` default check.

The first headset run showed the wheel itself inverted: aiming up lit (and
switched to) Ice, aiming right Plasma. PrimedGun's `PrimedGunRollFreeQuat`
levels the panel with right = forward x up = (-fz, 0, fx); the port's copy in
`vr_pad.cpp` had (fz, 0, -fx), the left vector. With up = right x forward that
basis is the level one rolled 180 degrees about the aim, so the frozen panel
was upside down: both of its axes, the hand-travel fallback's too, read
negated, and its centre sat 5.5 cm below the aim instead of above. The aim ray
itself was right, which is why nothing looked broken until the HUD showed the
hover.

- The wheel's maths moved to the header-only
  `platform/include/vr/vr_beam_wheel.h` (levelled frame, panel, ray or travel
  measure, four-way pick, C-stick direction, `EBeamId` order), with the sign
  fixed. `vr_pad.cpp` and `VrBeamWheelHoverBeam` use it.
- `tests/port_vr_beam_wheel.cpp` (`port_vr_beam_wheel_tests`) turns a
  simulated controller up, right, down and left from six facings, pitches and
  rolls and expects Power, Wave, Ice and Plasma, and checks the levelled frame,
  the travel fallback and the mappings. With the old sign it fails on its
  first check.

Confirmed in the headset: the wheel picks the box it points at and the HUD lights it. build/vr and build/nooxr
pass 39/39.

# Port notes

Open follow-ups and non-obvious facts for the port. Closed items are removed; see
git history. Build, run and test instructions are in `docs/NATIVE_PORT.md`.

## Open follow-ups

### Touch overlay: a short tap can be missed

SDL's virtual joystick is state-sampling, not event-queueing: a press and release
that both land between two updates leave only the release, so a quick tap on A or
Start can do nothing, mostly while a frame is stalled. Fixing it means latching a
press until the game has sampled it, and releasing the latch on an update the port
does not control. Documented in `platform/include/touch_pad.h`. Also: the cached
virtual-pad pointer would not survive a full `SDL_Quit()`, so same-process activity
recreation would need explicit close/detach/reset (not reachable today:
`SDLActivity` exits the process on a second creation).

### Prompt art coverage

- `0xe14dc493` (yellow "C" badge, a C-stick prompt) is in `platform/port_prompts.cpp`
  but no reachable screen has been seen drawing it; not the pause menu, map or HUD.
- The front end's B prompt and the HUD hint-memo prompt have not been photographed,
  and nothing prompt-related was checked on a device.
- Finding a texture hash: `MP_DUMP_TEXTURES=1` dumps only textures that have no
  replacement yet and writes the images, so a candidate can be looked at. Deleting a
  table row does not remove the static per-device replacement files in `textures/`
  (`PortTextures` registers them by filename); delete the files too.

### Archipelago

- The real world is `UltiNaruto/MetroidAPrime` (the 404 on 2026-09-27 came from a
  misspelled `MetroidAPPrime`; the repository is reachable). The location join is
  still verified only against `tools/ap-world-fixture/Locations.py` (retail's 100
  locations, synthetic AP ids from 50310000); map the real table with
  `tools/make_ap_config.py --strict`.
- `MP_AP_RESET_STATE=1` is the manual way to discard progress for a new game or an
  older save on the same slot and seed (the card exposes no save identity).
- `MP_RANDO_DUMP` takes precedence over `MP_RANDO_SEED` and returns before placement,
  so setting both looks like the seed was ignored. A seed run wants
  `MP_RANDO_SWEEP=1` and no `MP_RANDO_DUMP`.

### Validation gaps

- Windows runtime and full-game traversal were never validated beyond the CI
  startup check. Full-game ThreadSanitizer is blocked by reports in uninstrumented
  GLib/libdbus/nod startup code; the 205 GPU-free FIFO/GX tests pass under TSan.
- Retail save compatibility (MSB-first bit fields, big-endian CRC, legacy native CRC
  accepted) has had no directed round trip with a retail GameCube save.
- A Windows CI note: the port's own tests that need an unloaded process re-run the
  test binary (`fork`/`execv`, `CreateProcessA`); winsock2.h needs `NOMINMAX` first.
- A full eight-world sweep (~37000 frames) can end in
  `VK_ERROR_OUT_OF_DEVICE_MEMORY` loading the front end's first texture. The dump is
  already complete by then, so it is cosmetic for the sweep.
- Capture limits: the screenshot path (`F12`, console `shot`, via
  `aurora::request_screenshot`) does not include Aurora's ImGui layer, so the F1
  overlay cannot be verified from a capture; HUD memos are captured normally.

### Packaging

- Flathub: screenshots of the running game would show Nintendo's game, so none can
  ship; the app id is already `io.github.odrannnn.metroidprimeport`.
- The licence (`LICENSE` MIT over this project's own work; `NOTICE` excludes `src/`
  and `include/`) does not answer what may be done with a working copy of the
  decompiled game code; that remains a question for the copyright holder.

## Non-obvious facts

- **Audit of what a package contains**: no `.iso`/`.gcm`/`.wbfs`; the APK carries 162
  texture assets derived from Kenney's CC0 Input Prompts (attribution in
  `tools/prompt_icons/README.md`) and the third-party licence texts under `assets/`.
- **`OSDisableInterrupts` is a no-op on PC.** Anything the guest serialised with it
  needs a real mutex or ordering (DVD/ARAM transfer counters, `CDSPStream`
  `xec_readsPending`: publish state before starting an async read, drop completions
  for reads the stream no longer owns).
- **Plain `char` is unsigned on ARM**, so `-1` sentinels read back as 255. CMake passes
  `-fsigned-char` (`mp_signed_char`) and `platform/compat.h` asserts it.
- **`AIGetDMAStartAddr` truncates to 32 bits**; use the port's 64-bit accessor
  (`platform/ai_dma.cpp`). The AI DMA callback runs on the main thread because the
  guest mixer is not thread-safe. `MP_DISABLE_AI_AUDIO=1` isolates this path.
- **Aurora defers ARQ completion callbacks until `ARQPoll`**; loops that spin on a DMA
  token (`CARAMToken::UpdateAllDMAs`) must pump it.
- **`GXSetDrawSync`/`GXReadDrawSync` are real FIFO-ordered tokens.** The skinned-model
  workspace is freed when its token reads back, so an echoing shim corrupts draws.
- **Array sizes and endianness**: `GXSetArray` needs real byte sizes (0 draws nothing);
  runtime-generated arrays are host-native (`le=true`), and `ClearArray` is needed
  when a workspace pointer is reused each frame.
- **AGSC sample directory**: the disc form ends in a 4-byte `0xFFFFFFFF` terminator,
  so the ADPCM info blocks start at `(count - 1) * entrySize + 4`; `extraData` offsets
  are rebased onto the larger native `SDIR_DATA`. MusyX 2.0.0's `sndPopGroup` can
  leave voices referencing a popped group's samples, so group buffers live exactly
  as long as the group is pushed (`f2888a72`).
- **Wayland**: the game EFB stays at its configured 640x480 with
  `VISetFrameBufferScale(1)` and Aurora scales to the swapchain (otherwise the title
  background vanishes at fractional scales); compositor vsync is off in favour of an
  absolute 60 Hz deadline. SDL's Wayland backend can hang in `SDL_ShowWindow`
  (libdecor); see `docs/NATIVE_PORT.md`. Unattended runs on a Wayland session need
  `DISPLAY`, `XAUTHORITY` and `SDL_VIDEODRIVER=x11`.
- **Lock-on** (`CPlayer::WithinOrbitScreenBox`/`Ellipse`) compares screen position
  against fixed 640x480 tweak coordinates; they are scaled by the viewport size,
  otherwise the zone sits left of the reticle in widescreen.
- **Aspect** (`MP_ASPECT=4:3|16:9|window`): the game recomputes the render-mode width
  each frame (`CGraphics::PortResizeFrameBuffer`) and refreshes `CCameraManager`'s
  aspect; `AURORA_VIEWPORT_FIT` letterboxes instead of stretching.
- **Frame pacing**: the simulation is fixed-step at 60 Hz; uncapped (`F10`) only
  raises the presentation rate. The reported presented rate and throughput (wait
  excluded) differ at the cap and agree uncapped.
- **HD textures** (`MP_TEXTURES=<dir>`): Aurora's `tex1_<w>x<h>[_m]_<texhash>[_<tluthash>]_<format>.dds|.png`
  convention, `$` wildcards allowed. Dolphin packs use the same layout and
  `XXH64(data, size, 0)`, but the hashed size and TLUT handling are unconfirmed against
  a real pack.
- **`assets/initial_pipeline_cache.db`** holds machine-independent pipeline
  descriptions, copied beside the executable and merged into each user's cache.
- **Debug flags**: `MP_FAST_BOOT=1` skips the front end into a new game, so a
  Continue walk (`MP_SMOKE_CONTINUE`) needs it off. `MP_SKIP_CUTSCENES=1` fast-forwards
  cutscenes without a skip object (the frigate opening has none).
  `MP_SMOKE_SCRIPT`, `MP_SMOKE_SAVE` and the other smoke drivers are in
  `docs/NATIVE_PORT.md`.
- **Port hooks run from `CStateManager::Update`**, which only runs in `kSMT_InGame`;
  anything that must act while a menu is up has to run from `PortSmokeFrame` (main
  loop).
- **Android memory card path**: `CARDInit` fills an empty card path from
  `MP_USER_PATH` (unset on Android) or the working directory (not writable there).
  The port falls back to `SDL_GetAndroidInternalStoragePath()` and logs
  `memory card: storing under <path>`; start any device investigation of a card that
  the front end cannot identify from that line.
- **Android release signing**: release builds refuse the debug key unless asked
  (`tools/android_apk.sh` opts in with a stderr note unless `--strict-signing`);
  naming no signing config at all produces an uninstallable `app-release-unsigned.apk`.
- **A green Gradle build proves nothing by itself**: it can report success without
  compiling the C++. Check the object file postdates the edit.
- **Saves**: Prime saves at a save station (no save in the pause menu).
  `CARDCreate` alone leaves an 8192-byte zero file with CRC 0, which the game rightly
  calls corrupt; that is not a port bug.
- **Licensing**: Aurora and the vendored MusyX snapshot are MIT; the decompiled game
  and its assets stay Nintendo's, so ship no assets and require the user's disc. The
  earlier GPL recomp path (DolRecomp / ModernGekko) is kept separately and not linked.
