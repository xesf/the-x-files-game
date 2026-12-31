# Changelog

All notable changes to this project.

## 0.5.5 - 2026-12-31

- Linux and Steam Deck: gamepads work, with the same buttons as on Android and the Vita. On the Deck, start the game from Steam with a Gamepad controller layout.

## 0.5.4 - 2026-12-30

0.5.3 was tagged but not released: its DOS and Windows 9x builds failed.

- Fixed: the bullet in the warehouse pillar could not be reached, with the mouse either: the way back covered the closer look. Overlapping hotspots now take clicks in the original's order: characters, objects, exits, and the first of each.
- Keyboard and d-pad: the pointer goes to the things in the scene before the Artificial Intuition icon and the inventory, so a small hotspot in a close-up is no longer passed over for the icon in the corner.

## 0.5.2 - 2026-12-29

- Android: the app opens on a launcher that lists your games. Choose a folder on the device or on an SD card and play from it with nothing copied, or copy the game (from a folder or a zip) to the internal storage or the card. Games already in the app's folder are listed as they are. Quitting a game returns to the launcher.
- Android: Vortex (in progress) can be started from the launcher too.

## 0.5.1 - 2026-12-21

- Fixed: on a gamepad (the Vita, Android), pressing the d-pad to reach a hotspot could walk into a close-up or take an exit. The d-pad now only moves the pointer; A (Cross on the Vita) clicks. The keyboard's arrow keys still take exits.
- Fixed: the d-pad and Tab sometimes pointed at a hotspot that a click there did not select, because another hotspot covered its centre (177 hotspots in the game). The pointer now goes to a point of the hotspot that takes the click.
- Questions place their text where the original's box does: the first line starts at the top of the text area.
- Android builds without a release key are signed with `~/.android/debug.keystore`, so a clean build can still update an installed one.

## 0.5.0 - 2026-12-12

- Fixed: on the Vita, moving the pointer with a stick froze the game until the stick was let go.
- Fixed: on Android, the on-screen keyboard did not open for a save slot or a login, and what was typed did not reach the game. It now opens when you tap a text field and closes when the field is done.
- Fixed: Save, Load, Options and Help opened from the menu while a clip was paused showed the clip again after a click, and took no typing.
- Vita and Android: Start on the main menu no longer quits; use the menu's Quit.
- Android: an APK for phones, tablets and Android handhelds (`make android`). The touch screen, gamepads, a mouse and a keyboard all work; the game goes in the app's folder, `Android/data/io.github.xesf.xfiles/files/game/`.
- The camera works like the original's: each click on the view takes a photo of what is under the viewfinder, the viewfinder shows the photos left, and a full camera (24 photos) only sounds `DeadShtr.amv`.
- Photos keep the time in their clip and the part of the frame shot, in our saves and in `.x` saves; the computer's photo screen shows that part.
- Fixed: photos of a movie frame were blank on the computer's photo screen.
- Downloading the photos to the computer empties the camera, as in the original. The computer holds 60 photos and says so when it is full; its photo screen scrolls five at a time.
- The Alt shortcuts of the original: Alt+0 to Alt+9 set the volume, Alt+A, M, R, T and V switch Options settings, Alt+P pauses and Alt+X quits.
- The alien blast fades to white and leaves no way out of the view, as `AlienBlast` does.
- Questions show in the engine's own box: the moving blue panel, black Courier New text, and its Yes, No and OK buttons.
- Quit asks "Do you want to save your current game?" first, following the Options setting for saving on exit; Yes saves into the slot used last.
- Save files take their slot's name (`<NAME>.xfs`), as the original's do; slot names are typed in capitals with the original's letters. Saves from older builds are moved to their names.
- Willmore's journal and the suicide note use the handwriting font shipped with the game (ZonkersHand, `jrn.ttr`).
- Matches the original more closely: the night vision tint, the flashlight beam's size, the viewfinder's counter, the location card without a shadow, and the intro teaser placed lower, centred on the screen.

## 0.4.6 - 2026-11-07

- Fixed: the release build for macOS used a runner image GitHub no longer provides, so 0.4.5 was never published. The builds use `macos-15`.

## 0.4.5 - 2026-11-07

- Releases send the Vita VPK to VitaDB. A `vitadb` workflow sends an existing release again by hand.

## 0.4.4 - 2026-11-03

- Fixed: the Vita would not install the VPK (error 0x8010113D). The LiveArea and icon pictures are 8-bit palette PNGs again, as the Vita requires.

## 0.4.3 - 2026-11-03

- Fixed: the DOS and Windows 9x builds failed on the script reader added in 0.4.2. No change to the game.

## 0.4.2 - 2026-11-03

- Episode 3X99: a new row under Quit in the main menu plays the whole story by itself, from a new game to the credits, with the pointer moving to each thing before it is clicked and every clip played to its end. Escape (Start on the Vita) stops it. The steps are built from the disc scripts by `tools/episode/make_episode.py`.
- Test scripts: `watch on` plays steps as the episode does.

## 0.4.1 - 2026-11-03

- Vita: the LiveArea and boot images use the game's own art: the cover as the icon, a hero picture with the logo as the boot picture and the start-up image, and the hero as the LiveArea background.
- Vortex (in progress): dialogue choices, captions, the uber device with its moods and event log, saved regions, screen update effects (wipes, iris, dissolves), the menu's pause and RESUME MOVIE. Every opcode the sequences hold is now decoded. Discs are read as folders (`VORTEX_1` to `VORTEX_3`).
- The X-Files game code moved to `src/games/xfiles`, with the Virtual Cinema reader in `src/games/xfiles/vc`.

## 0.4.0 - 2026-10-21

- Atoms: characters answer items in hand with their stock replies. Pointing the gun, handcuffs or stiletto gets "Don't do that"; a click with an item follows the original's table ("I don't want that", "I don't know anything about that"); the gun or stiletto on someone ends in prison, the handcuffs out of the FBI; taking the binoculars, flashlight or night vision goggles in hand gets a reply from a character in the view. A character's own triggers for the item come first.
- Questions asked again vary: "I just told you", "As I just said", "What's the matter with you", a yes or no, or, from the fourth time, sometimes no answer.
- The inventory stays usable while clips play.
- PDA map no longer dimmed.
- The earlier HyperBole games (in progress): game detection and `xfiles --game`, a shared stage runtime, and a first Vortex module that plays the opening, the menus and the Day 3 scenes. New formats for them: 8-bit `raw ` PCM, SZDD, Windows bitmaps (RLE8, Microsoft Video 1), WAVE, Apple Graphics (`smc `) video and MIDI music. `tools/ne` lists 16-bit NE executables.

## 0.3.1 - 2026-10-20

- Idea icons: while talking, the character's ideas show above the picture with their names on rollover; a click asks about one, and the TALK list leaves them out.
- Screen positions from the Help screen: emotion icons from x 210, action icons on the right, the inventory at (20, 428), the evidence row at the left of the icon band and always shown in the Crime Lab.
- Dialogue box: HISTORY questions in grey; the scroll column centred under the close box.
- Captions give way to an icon's rollover name.
- Evidence icons cut out by their alpha plane.

## 0.3.0 - 2026-10-20

- Tools in hand use the game's own pictures and sounds: the camera's movable viewfinder and shutter, the gun's gunsight and gunshot, the flashlight's beam picture (also in lit rooms), the night vision goggles' frame, the binoculars' mask. The bar shows the item in hand alone; hotspots show no cursors of their own while a tool is in hand.
- Scenes react to the tool in hand where the data says so (the gun on characters, a photo where the scene allows it); aiming the gun or the camera runs a move's triggers without leaving the view.
- Subliminal Messages: with the option on, a word from xfiless.dll flashes for one frame every 6 seconds; translations can add xfiless.txt.
- Page turns play one of the five page sounds, over the ambience.
- Flashlight beam size from its option (Wide, Medium, Small; smaller outside); the beam and brightness options cycle as the original's; the Best Quality and Best Performance presets set what the original's set.
- Dialogue box: the scroll arrows and bar sit under the close box; a translation's tab words stay inside the tab.
- Pictures cut out by their alpha plane where they have no blue key (the camera's viewfinder).
- Fixed: timer triggers of a layout no longer get skipped when another layout closes.
- IDA: the tool objects and assets, the subliminal text object, the flashlight and preference code, the keyboard shortcut handler, page sounds.
- Tests: play script `gun-reaction.txt`.

## 0.2.6 - 2026-10-19

- Crisp Courier New: the location card, rollover and inventory names, dialogue questions and typed fields no longer look grey and soft; captions and the other fonts keep smooth edges.
- Rollover names, the location card and the credits have a drop shadow instead of an outline.
- The main menu's opening animation plays once; coming back to the menu shows it finished.
- Inventory names are centred under what the item's picture shows.

## 0.2.5 - 2026-10-18

- Main menu: RIGHT.mov's sound with the labels coming in and with each rollover; the game's cross cursor, which follows the pointer. The menu holds the game: clicks, Backspace and typing no longer reach the view behind it.
- Loading a game (Previous, Load) no longer fades the picture to black.
- Options: a Language tab and panel like the Audio panel; the tab's name is drawn in the letter style of the other tabs.
- Help screen: each part shows its own text and highlight while the rest of the screen dims; the Artificial Intuition text no longer covers it.
- Inventory: the plain picture by default and the lit one under the pointer; names under the icons in Courier New 10; the item in hand shows its own cursor and is the only item in the bar; moving back to the bar or a right click puts it away.
- The Artificial Intuition icon shows only while a hint is there; the menu icon no longer covers it.
- Dialogue box: TALK questions in white, HISTORY in grey; a scroll bar with its thumb when the questions overflow; the box stays inside the clip's picture; a translation's tab words sit 2 pixels higher.
- Arrow keys take the view's exits (Left, Forward, Right, Back); Ctrl+arrows step the pointer.
- Layouts hold the scene: with the computer, a close-up or the PDA up, the view's hotspots take no clicks.
- The computer's labels in the exe's colours and fonts (the ING's field names were white on white); Portuguese no longer moves the computer's items.
- A close-up during a conversation gets its own cursors (Skinner's travel requisition shows the zoom eye).
- The PDA's pictures key out their white background.
- Questions: Willmore's question clip plays before what the question's triggers queue (the Comity Inn clerk's rooms).
- Looping view clips with a sound track play it (the Comity Inn TV).
- Timer triggers no longer skip a layout when another closes (two hint overlays on the same timer).
- Tests: play script `ai-overlays.txt`; script commands `rpress`; window scripts' `point` moves the pointer as a real move does.

## 0.2.4 - 2026-10-18

- Views show only their first enabled full-picture loop: Willmore's desk has its letter and files again.
- Close-ups with pages: the page strips (next, previous) and zoom areas take the pointer before the full-screen "back up" area, so documents page and zoom again.
- The PDA map shows open places as red dots: a layout item draws its enabled pictures in order.
- Language folders must be named by a 2- or 3-letter code (maybe with a region), so `media` and `saves` are not taken for languages.
- Vita: a finger moves the pointer and highlights what is under it; a short tap clicks. The sticks start at 120 pixels a second past a smaller dead zone, up to 900.
- IDA: 82 names from `tools/ida/names.txt` applied to the database.
- Tests: window scripts for pages and the PDA map; the play command `items`.

## 0.2.3 - 2026-10-17

- Languages: a game folder can hold several releases in folders named by language (`en`, `de`, `fr`, ...); the Options screen chooses the voices and the text apart (`XF_VOICES`, `XF_TEXT`). Captions for dubbed clips come from the English clips.
- Translations: a folder of text files (string tables, documents, SRT captions) adds a text language; `xftool lang-export` and `lang-check` help make one.
- Documents and mail headers draw their accents and curly quotes; the mail list reads translated header names.
- Search words match without accents, and in both the translation and the release's own words.
- The location card, the rollover names of icons and items, and a translation's dialogue tabs follow the text language; the card writes the date and time the language's way.
- Japanese text: Shift-JIS documents, a Japanese system font (or `font.ttf` in the language folder) under the game fonts, line breaks between Japanese characters.
- Text sizes and fonts as the original draws them: Courier New for the location card, dialogue questions, rollover names and typed fields; captions in a 12-pixel sans-serif font under the picture.
- Fonts: TrueType collections, and `.ttr` or `.ttf` names in each language folder.
- `make run` uses `data/` when it holds language folders.
- IDA: 73 more functions named.
- Vita: a padded code segment, so the build no longer fails at random in vita-elf-create.
- Vita: three display buffers and a single vertical-blank wait instead of the 30 fps cap, which held up clips and made the pointer jerky.

## 0.2.2 - 2026-10-16

- The Vita draws the frame with its GPU; the CPU path stays as the fallback.
- The Vita builds its display rows in cached memory and copies them whole.
- The Vita plays the QuickTime clips instead of the slower DVD ones (`XF_DVD_VIDEO` overrides).
- The Vita runs at a steady 30 frames a second.
- On the Vita, a text field opens the system keyboard, and the right stick moves the pointer too, at the same speed at any frame rate.
- The icon, inventory and evidence lists are built once instead of scanning the database every frame.
- The log can go to a file, flushed after each line; the Vita writes `xfiles.log` when `profile.txt` is in the game folder.

## 0.2.1 - 2026-10-16

- Video decoding and drawing use every CPU core (three on the Vita): MPEG-2 slices, JPEG transforms and colour conversion, DVD picture conversion, the screen composition and the Vita's display conversion.
- The original 4:3 screen is the default everywhere, the Vita included; the wide layout stays a desktop option.
- A frame sleeps only for what is left of its time, so slow devices are not held back further.
- `XF_PROFILE` (on the Vita, `profile.txt` in the game folder) logs the time of each stage of a frame.

## 0.2.0 - 2026-10-16

### Media

- The DVD edition's `.vob` clips play: an MPEG-2 video decoder, the DVD's LPCM sound and its opening titles.
- A `media` folder in the game folder for clips the install lacks, such as the CD clips a DVD install leaves on the disc.
- View clips that play once have their sound and captions, and run their end triggers when they end.

### Gameplay

- Every game ending the data can reach plays: 26 of 28 (one is orphaned data, one needs a missing clip), each with a play script.
- Scully's PowerBook login works, and a refused computer login shows its message, including the four hidden ones.
- The computer's login connects with Enter, and Tab moves to the password.
- Random chances differ from run to run and across Try again, as in the original.
- Smolnikoff's barricade: a goon who misses no longer kills Willmore.
- The phone stops ringing once a call is answered.
- The opening credits and their music start together, when Cook leaves after the answer clip.

### Interface

- Keyboard and d-pad navigation: arrows, Tab, Enter and I; on the Vita, the d-pad, R, L, Square and Triangle.
- Wide screens: the scene sits higher, smaller on very wide screens, so the emotion icons never cover it.
- Layout text uses the original pixel sizes: messages and mails fit their boxes.
- Captions show under the emotion icons, not behind them.
- Close-up pictures are no longer cut at the bottom.

### Tools and tests

- `xftool vob`, `vob-yuv` and `vob-audio`; `hdb-up` shows what leads to any object; `hdb-viewclips` lists the view clips with end triggers.
- Play scripts for the endings and the logins; the `clipend` script command.

## 0.1.0 - 2026-10-16

The first release: the whole game plays from the original game files.

### Engine and data

- NeoAccess reader for `XFILES.HDB` and `XFILES.GAM`, with the field layout of every game class.
- Action interpreter: trigger kinds, expressions, parameters kept per trigger, and the engine functions the game data calls.
- Scene graph: nodes, locations, viewpoints and views, with their entering and leaving triggers.
- Game text from the `xfilest.dll`, `xfilese.dll` and `xfilesc.dll` string tables.

### Media

- QuickTime movies: Cinepak, Photo JPEG, Motion JPEG A and Apple Video (rpza) pictures.
- Sound: IMA ADPCM, PCM and QDesign Music 1 (QDMC), with a software mixer.
- Subtitles from text tracks, PICT pictures and PFF bundles.

### Gameplay

- The whole story plays, from the intro to the end credits, on all seven discs.
- Conversations, emotion and action icons, inventory, evidence and the lab's evidence bar.
- Travel, location cards, timers, the flashlight, night vision, binoculars and fades.
- Gunfights, the bomb, the isolation chamber, deaths and Try again from a checkpoint.
- The cell phone, the ING database, mail (reading and writing), photos, the Media Index, the PDA notes and address book, the journal and the Bible.
- Artificial Intuition hints, with the spinning icon in the top-right corner.
- Opening credits: the cards from `xfilesc.dll`, with the credits music.

### Interface

- Main menu with its animations: the background, the centre loop, the item rollovers and the title's rollover.
- The menu during a game: Escape or the X icon, the game holds, Return resumes.
- Options screen: game play, graphics and audio settings, saved between runs; Closed Captioning can be turned on.
- The game's own cursors, with the white cross as the default pointer.
- Wide layout: the scene fills 16:9, 16:10 and ultrawide screens, the interface goes around it.

### Saved games

- Save and Load screens with three slots, Previous, and our own save format.
- Load and write the original engine's `.x` saves, including the 1998 beta saves.

### Platforms

- macOS, Linux (Steam Deck), Windows, Windows 9x, DOS and PlayStation Vita builds.

### Tools and tests

- `xftool`: inspect HDB objects, movies, pictures and sounds, and play the story from scripts.
- Play scripts for every disc and for the strategy guide's side routes, run headless.
- Window scripts for the menu and the opening credits.
