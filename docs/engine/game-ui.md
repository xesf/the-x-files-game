# Game interface

The parts of the screen the player works with besides the view: the
location card, the dialogue box, the emotion and action icons, and the
inventory. Positions are in the 640×480 screen. The video and the view
picture take the 600×240 area at (20, 90).

## Location card

`StartVideoText` shows the place, the date and the time over the next
clip (see [scene-graph.md](scene-graph.md#location-card) for the text).
`VideoText_start` (0x483A30) draws it as a text object:

| Property | Value |
|---|---|
| Font | Courier New, 12 pixels (font number 4 of `Font_select`, 0x53C520) |
| Position | Lower left of the clip, 15 pixels from its left and bottom edges |
| Typing | One character every 50 ms |

`Font_select` maps font numbers to Windows font families: 2 Times New
Roman, 3 Arial, 4 Courier New. The game's own fonts (`Dlg.ttr`,
`Jrn.ttr`, `Phn.ttr`, `Hcd.ttr`) are installed at start-up. The explorer
loads Courier New from the system fonts.

### Text sizes

`Font_select` passes its size to `Font_create` (0x53D560), which sets
`lfHeight` to minus the size: every size is in pixels. The texts drawn in
code, with no size in the game data:

| Text | Font, size | Where |
|---|---|---|
| Location card | Courier New 12 | `VideoText_start` (0x483A30) |
| Dialogue questions (TALK and HISTORY) | Courier New 12 | `DialogBox_init` (0x482D00) |
| Rollover names (icons, inventory, evidence) | Courier New 14 | `App_init_screen` (0x48F870), text object 0x6BD2F8 |
| Typed text, FBI login and ING search | Courier New 14 | 0x468660, `ING_clear_search` (0x407990) |
| Typed text, the PowerBook's login | Courier New 12 | `Login_powerbook_reset` (0x4F2C30) |
| Save and Load slot names | Courier New 18 | `SaveSlots_layout` (0x4CBDB0) |
| ING result line | Courier New 16 | `ING_cook_prints` (0x514BB0), `ING_plate_search` (0x514DE0) |
| Captions | Geneva 12, white on black | The clips' own text tracks: a 600x20 strip under the picture, centred |

QuickTime for Windows draws the captions' Geneva with Arial; the
explorer loads Arial from the system fonts, else uses `Dlg.ttr`.

## Dialogue box

Clicking a character with nothing in hand opens the dialogue box with
the questions Willmore can ask (see
[game-state.md](game-state.md) for conversations). The art is fixed in
the engine (`DialogBox_load_media`, 0x482610), all in `x.pff`:

| Media | Picture | Size |
|---|---|---|
| 34761 | `folder-talk.pic`, the TALK tab in front | 246×120 |
| 34760 | `folder-history.pic`, the HISTORY tab in front | 246×120 |
| 34762 | `scrollbar.pic` | 12×68 |
| 34763 | `thumb.pic` | 12×10 |
| 34759, 34764 | `up.pic`, `down.pic` | 12×10 |
| 85383 | `historyNONpatch.pic` | 94×12 |

Pure blue (0x0000FF) is transparent in these pictures.
`DialogBox_place` (0x4810A0) centres the folder on the character,
keeps it inside the clip's picture (the rectangle at 0x6C0EE0, x 20 to
620), and puts its top at y 285. The box shows again as
soon as an answer has played, with the remaining questions.

The TALK tab lists the questions not asked yet, in white; the HISTORY
tab lists the ones already asked, in grey. Clicking a tab label switches between them. The
box closes with Escape, the close box at the top right, or a click
outside it. When a tab holds more questions than the box shows, the
right edge, under the close box, shows the up and down arrows with `scrollbar.pic` between
them and `thumb.pic` at the scroll position; the arrows scroll one
question at a time.

The text of a question is its icons field, a type 6 media reference:
the number of a string in `xfilest.dll`. That DLL holds 1015 strings in
`RT_STRING` blocks of 16. The other DLLs hold the error texts
(`xfilese.dll`), the credits (`xfilesc.dll`) and the subliminal words
(`xfiless.dll`).

`RegDlgAss` names six dialogue assets in the data, but this build of
the engine ignores the call.


`DialogBox_init` (0x482D00) gives the question lists Courier New 12.
The colours set at start-up (0x4A74C0, 0x4A6BF0, 0x4A6C30) are blue
(46, 107, 140), a lighter blue (65, 140, 175) and grey (205, 205, 205).
The shipped game shows TALK, the questions not asked yet, in white, so
our engine draws TALK in white, the lighter blue under the pointer, and
HISTORY, the questions asked, in grey. `DialogBox_init` gives the first
list (0x6C0270) grey (205) with white as its highlight, and the second
(0x6C03C0) the darker blue with the lighter blue as its highlight
(0x4177D0 sets the normal colour, 0x4832F0 the highlight, 0x4832E0
turns the highlight on for both). Which list is TALK, and whether the
highlight is the colour under the pointer, is not traced yet; the
spacing of the lines comes from the list widget and is not traced
either.

Asking a question queues Willmore's question clip first, then runs the
question's triggers (what they queue plays after it), then queues the
answer. Asking the Comity Inn clerk for the rooms (question 22650) has
no answer of its own: its triggers queue her "Here we go" at the room
(clip 19937) and go there.
## Opening credits

The first scene in the Field Office rolls the opening credits. Answering
Cook with the "Funny" emotion icon (18172) runs `RollHdCredits` and plays
`FOCredit.mus`; two views run it on entry too. `RollHdCredits`
(`0x459960` -> `0x45B640`) starts the credits object at app + 0x104:

- Its cards are the strings of `xfilesc.dll`, one per card, with a line
  break between the role and the name ("Also Starring" / "JORDAN LEE
  WILLIAMS").
- A card comes every 4500 ms and shows for 3000 ms (`0x401EE0`).
- The cards start with the clip of Cook leaving, right after the answer
  clip: that clip's start triggers call `RollHdCredits` again. The call
  from the answer's action list only arms them; our engine starts them
  then if no clip does it first, once the queued clips have played.
- The first card is string 4 when the intro played (strings 1 to 3 name
  the stars and the creator), and string 1 when Skip Introduction is on.
- The cards end at the first missing string. String 22 is missing, so the
  opening shows strings 4 to 21. Strings 23 to 28 (the producers, the
  writers and the director) are not shown.
- The text is Typist (`Hcd.ttr`) 12 point, centred at the bottom of the
  scene strip, 5 pixels in (rectangle `0x6C4988`).
- The credits music starts with the first card. The action that plays
  `FOCredit.mus` comes right after `RollHdCredits`; our engine holds the
  sound until the cards start.

We draw the cards in white with a black shadow, over the scene, so they
scale with it in the wide layout. They follow the game clock, so they wait
behind the main menu.

## Emotion and action icons

Some scenes let the player answer with an emotion, or act, by clicking
an icon. These are `VCEmotionIcon` and `VCActionIcon` objects:

| Field | Content |
|---|---|
| u32 | `VCName`, for example "Field Office N1A Cook - Funny" |
| u32 | 0 |
| u32 | `VCAssetRefList`: the icon, an 80×60 looping clip (`Graphics:Icons:emotion icons:funny.mov`) |
| u32 | 0 |
| u32 | `VCAssetRefList` |
| u32 | `VCTriggerList`: kind 0 runs on a click |

A scene enables its icons for a while and disables them again. At the
start of the game, Cook's greeting (`SC03C.mov`) enables three: Funny,
Indifferent and Paranoid. If the player does not choose within 30
seconds, timer 0 disables them and Cook goes for a second cup of
coffee. The help text says rolling over an icon shows the emotion. The
explorer shows the enabled icons in a row 10 pixels below the video, and the name
after the dash under the icon on rollover. Choosing one disables all
the icons shown. Action icons only appear with Artificial
Intuition on.

## Inventory

`VCInventory` objects hold a name, the icon, the rollover icon, 0, a
cursor and a trigger list. The first picture is the lit one, which
shows under the pointer and for the item in hand; the "rollover"
picture is the plain one, which the bar shows otherwise. The icons are 30×40 pictures in `x.pff`. The
help text says the inventory shows when the pointer moves to the bottom
of the screen, and the item in hand stays on screen. The explorer shows
the icons of the items the player carries along the bottom, at y 422,
when the pointer is below y 410. The name of the item under the
pointer shows under its icon in Courier New 10, centred on what the picture shows (some pictures sit in the left part of their slot). The inventory stays usable while clips play and
during conversations: picking an item does not stop the clip.

An item in hand shows its own cursor. The cursors are named after the
items (`InventoryLockpick`, VCCursor 31907), as are the GAM's inventory
values (`Inventory_iLockpick` = 12, the value `OnInvClick` puts in the
variable that `RegCurrInvVar` registers); our engine pairs them by name,
with a few names that differ (`PhotoM&S` and `PhotoMulderScully`,
`Videotape` and `8mmTape`, the faxes and `Fax`). The exe's own table for
this is not found yet. Items with no cursor (the PDA, the phone) keep the
usual pointers. While an item is in hand, the bar shows that item
alone and lit, so the player sees what is in hand. Moving
the pointer back to the bar, or a right click, puts it away.
## Cursors

A `VCCursor` holds the hot spot x and y (16 bits each), a name and a
media list. The pictures are `.pic` files in `x.pff`; a `.pff` cursor
is an animation from its start frame to its end frame.
`VCDefaultCursors` (321) names the cursor for characters (290, lips)
and for objects (7164, eye). Moves use the cursor of their hotspot, and
the backdrop of a close-up uses 287 (back up). With an item in hand,
the cursor is the item's cursor picture. Everywhere else, the dialogue
box included, the pointer is the window's own cursor: resource 129 of
the exe (`0x459230` registers it with the window class), a white cross
with a black outline and its hot spot at (7, 7). Our engine draws the
same cross. The spinning blue X (25541,
`Graphics/cursors/Blue X Icon Picts/BlueX.pff`, 12 frames) is never
shown: `RegXCursorAss` (`0x4BBAF0`) ends in an empty function in the
shipped build.

## Character lines

A `VCCharView` has its own media list: what the character says when
clicked, before the questions, such as a clerk's "Can I help you?" or
Wong's "You're back.". The first enabled entry plays. Its start
triggers can change the scene: Skinner's "That sedan has been
following us..." at the warehouse shows the car.

## Camera

Clicking the camera in the inventory runs `OnCameraClick`, which puts
the camera in hand. The camera holds 24 photos; the computer downloads
them later. `PhotoDownload` (0x4B2C30) marks every photo downloaded and
sets the camera's count to the photos not yet downloaded, so the camera
is empty again; the computer keeps them all.

A click on the view with the camera in hand (0x4DE240):

1. The shutter sounds (0x4DEC30): `Camera.amv`, or `DeadShtr.amv` when
   the camera already holds 24 photos.
2. Under 24, a photo is taken (0x4DED80). It is of the media under the
   pointer: a moving picture of the view, or else the view's still. The
   photo keeps the media, the time in it and the part of the frame
   shot: the viewfinder's width (its picture is 320×241), slid to stay
   inside the 600 pixels of the picture, and the picture's whole height.
3. The viewfinder shows the photos left, 24 less those held
   (0x4DE9F0): red text with no shadow at (3, 5) in its picture, in the
   Windows System font. Our engine draws it in bold Arial.
4. The click goes on to the view's hotspots, as for the gun.

A scene can also take a photo itself: `TakePhoto(media)` (0x4BCCC0),
through `Camera_take_photo` (0x4D8FE0), keeps a 300×240 photo of the
whole media. The data calls it once: the licence plate of the car at
the warehouse.

The plate is taken by clicking the camera in the inventory, not by
aiming at the car. Entering the car's view (3109) sets
`iCurrViewSpecial` to `iCurrViewRailYard8243` and starts a 10-second
timer. While they match, the camera's click list plays "Willmore takes
photo of NSA men" (23478) and calls `TakePhoto(79662)`, the plate
picture `nsaPLATE.pic`. When the timer runs out first, "NSA men drive
away" (23486) plays and the chance is gone. The end of the photo clip
calls `DeselectInv` and `SelectInv(item)`, which puts an item in hand
without running its click list, to give the camera back. A click on the
car with the camera already in hand takes an ordinary photo only: a
1998 save holds one of the car driving away (23486).

## Evidence

Evidence the player collects is a `VCEvidenceIcon` (class 0x49), with
the same fields as `VCInventory`. The engine rebuilds the evidence
icons with each view (`view_build_display`, 0x477000) from two lists:
the collected evidence, and the kit's copies ("Black Powder (warehouse)
- KIT"). A new piece of evidence runs its kind 8 triggers, which call
`EnableKitIcon(copy)` (0x4B5F20) to put its copy in the kit.

`DispEvIcons(1)` (0x4B5B40) shows the collected evidence as a second
row above the inventory, and `DispEvIcons(0)` hides it. At the Crime
Lab the loop where Amis leans on the window turns it on, and leaving
the view turns it off. Clicking a piece runs its kind 0 triggers: the
technician's answer plays and the piece goes away. Icon 56185, "AI
Icon", is the Artificial Intuition icon, not evidence.

With the pointer on the evidence kit, the collected evidence pops up
beside it (`RollOnEvKit`, 0x49FDB0, on the kit's mouse over and mouse
off triggers); the popup closes when the pointer leaves both the kit and
the popup. A click on the kit closes it (`EvKitIconClick`).

A view's clip can change while the player stays in the view, when a
trigger switches its media list. The old clip's kind 9 triggers run,
then the new clip's kind 8 triggers.

## Darkness and the flashlight

Some places are dark: the warehouse mezzanine by day, and the
warehouse at night.

| Function | Address | Use |
|---|---|---|
| `OnFLightClick(item)` | 0x4B7530 | Takes the flashlight in hand. Its inventory click also opens the dark moves of the view |
| `SetFLightProps(mode, place, beam)` | 0x44B4C0 | Mode 1 by day, 2 in the dark; place `'I'` inside, `'O'` outside; beam `'B'`, `'M'` or `'D'` |
| `SetLBoxTint(r, g, b)` | 0x4BC410 | Tints the letterbox around the picture, for example (20, 20, 50) at night |
| `ClearLBoxTint()` | 0x4B5AA0 | Black letterbox again |

`SetFLightProps` keeps its three values in globals (0x6B56B4 ..), and
the flashlight's cursor (0x49EA10) reads them with the player's beam
preference. 0x49EA10 picks a level from the scene's light (B, M, D) and
the brightness preference (B, M, D): the two letters' ranks added, 0 to
4. In a dark view the level changes the beam picture itself: level 0
blends it toward white by 0xEE, 1 by 0xC8, 2 leaves it, 3 and 4 blend
it toward black by 0xC8 and 0xEE. In a lit view the beam is darkened by
0xC8 and a grey of 0x50, 0x80, 0xA0, 0xC8 or 0xDC by level goes with
it. The beam is the scaled 243×240 picture centred on the pointer, an
odd width rounded up. How the engine puts the beam over the view is not
traced: the explorer darkens the view to 7% of its brightness (20% in a
lit view with the flashlight) and lights it under the beam picture.

The night vision goggles (0x4A7EC0) draw the view with QuickDraw's
blend ink and the colour (0, 150, 100) set at 0x4A6BB0: red goes, green
keeps 150/255 and blue 100/255; then the goggles' frame (600×241) at
(20, 90).

### The tools in hand

Clicking a tool in the inventory runs its `On...Click` (0x4B7390 to
0x4B7780). Each puts the tool in hand (0x49AB40) and, while something is
in hand, creates the tool's own object over the view: the camera's
(0x4DDEB0), the flashlight's (0x49E680), the gun's (0x4C2AD0) and the
night vision goggles' (0x5109C0); the binoculars show the view's
close-up. At start-up 0x41AEA0 registers each tool's assets:

| Tool | Assets | In hand |
|---|---|---|
| Camera | `moveableviewfinder.pic` (34749), `Camera.amv` (34747), `DeadShtr.amv` (57104) | The viewfinder follows the pointer inside the picture, with the photos left; a click takes a photo (see [Camera](#camera)) |
| Gun | `Gunsight` cursor (7158), `gun.amv` (34743) | The gunsight; a click fires |
| Flashlight | `flashlightmask.pic` (34745) | The view lit through the beam picture, scaled by the beam preference; in a lit view the rest dims at alpha 0xC8 (`FLight_darken`) |
| Night vision goggles | `nightvisiongogmask.pic` (34751) | The view in green under the goggles' frame |
| Binoculars | `binocularmask.pic` (34753) | The view, or its close-up, through the binoculars' mask |

With a tool in hand the view's hotspots show no cursors of their own,
but they take clicks: their triggers check the tool in hand. While the
gun or the camera is aimed, a move runs its triggers but does not leave
the view. Where the data has no reaction to the tool, nothing happens:
Skinner and Shanks in Shanks's office react only to the Mulder and
Scully photo and the travel request; the characters of the Comity Inn
react to the gun. A
photo is taken where the scene allows it, by a clip that calls
`TakePhoto`. While a tool or any item is in hand, the inventory bar
shows that item alone.

The evidence icons draw their object on a white ground that their alpha
plane removes (alpha 0 is clear). The PICT decoder applies such a plane
to a picture that has no blue key.

### Idea icons

A `VCIdeaIcon` (class 0x4A) holds a name, its rollover picture, its
picture, 0, its label and a trigger list. A character's `VCIdeaMapList`
pairs ideas with conversations. While the player talks to a character,
the ideas the player has (enabled) whose conversation is enabled and
not asked yet show above the picture; the Help screen: "Clicking on a
character may also bring up any available Idea Icons (found at the top
of the video window)". A click on one asks its conversation, which then
shows under HISTORY; the TALK list leaves these out. The rollover name
shows under the icon. The original also lets the player drag an icon
onto the character; our engine takes a click.

### Screen positions

The Help screen (layout 50460) is a picture of the game screen with an
area per element; our engine places the elements there:

| Element | Help area | Our engine |
|---|---|---|
| Idea icons | (24, 22)-(224, 84), above the picture | From x 24, 12 apart, centred in rows 22 to 84, while talking |
| Evidence icons (the Crime Lab) | (11, 327)-(149, 376) | From x 18, 44 apart, at y 332, always shown |
| Emotion icons | (207, 340)-(390, 407) | From x 210, 95 apart, at y 343 |
| Action icons | (432, 334)-(620, 403) | From x 443, 92 apart, at y 343 |
| Inventory | (20, 428)-(198, 468) | From x 20, 38 apart, at y 428 |
| Main menu icon, AI icon | (547, 13)-(583, 50), (547, 55)-(601, 87) | Top right |

An icon's rollover name shows under the icons, where the captions go;
while the pointer is on an icon, the captions give way to its name.

## Computer

Willmore's computer is a set of interface layouts. Typing goes to the
item with focus (`SetIItemFocus`): the item's kind 3 triggers run with
the key as the event value.

| Function | Address | Use |
|---|---|---|
| `LoginInit(kind)` | 0x47D090 | `'C'`: clears the fields of Willmore's computer; `'P'`: Scully's PowerBook (0x4F2C30) |
| `LoginClick` | 0x4B7250 | Moves the focus to the clicked field. Where there is no keyboard (the Vita), our engine then opens the system keyboard (`plat_text_input`); its text replaces the field's |
| `LoginKeyPress(field, key)` | 0x46A000 | Adds the key to the field; backspace removes one. Fields 1 and 2 are the computer's, 3 and 4 the PowerBook's; both logins share one name and one password |
| `PswdConnect(result)` | 0x4598B0 | Checks the computer's login (0x459AB0) |
| `PwbkOK(result)` | 0x4F3070 | Checks the PowerBook's login |

In both logins Return runs the OK button's list and Tab moves between
the name and the password (0x4F3500).

`PswdConnect` compares the name, ignoring case, with media 57905
(string 937, "craig willmore") and the password with media 68915
("shiloh"). The password field shows stars. A refused login shows a
message: one item of the message layout 60115 (0x4A3FE0), then the
fields clear. Four hidden name and password pairs have their own
message:

| Name | Password | Message item |
|---|---|---|
| dwight | xyzzy | 92089 |
| nickolai | jason | 92097 |
| angelina | jason | 92105 |
| twila | jason | 92113 |

Any other pair shows 67487 ("Incorrect password or account name"), or
67500 (the password hint) once three tries with Willmore's name have
failed (variable 5327).

Scully's PowerBook opens from the inventory. Its name field holds "Dana
Scully" and the focus. `PwbkOK` wants her name and the text of media
68910, which is string 1100 of `xfilest.dll`: an empty string. That pair
sets the result variable (1784), but every try, right or wrong, counts
(variable 5326) and shows 67487. From the fourth try on it shows 89627
and disables both fields.

`SetIItemText(item, text, color, font, size, bold, align)` writes a
`SetIItemText(item, text, color, font, size, bold, align)` writes a
label on a layout item: `font` is `'H'` (`Hcd.ttr`) or `'c'` (Courier),
`size` is the character height in pixels (0x53D560 creates the font with
`lfHeight = -size`), `bold` is `'y'` or `'n'`, and `align` is `'l'`,
`'c'` or `'r'`. `RelocateIFace(left, top, right, bottom, event)` moves
the item whose trigger is running.

The letters, from 0x47D560: colour `'w'` is white and `'b'` (and any
other) black; font `'H'` (Helvetica) is Arial (`Font_select` font 3), any
other Courier New (font 4); `ScrollTextList` (0x480850) chooses its font
the same way. The ING's field names and its search options are such
labels, black on its white page.

## ING searches

`INGSearch(category, database)` runs on the computer's search button.
The category is `'P'` (phone), `'L'` (licence plate) or `'N'` (name). The
database is `'Z'` civilian, `'F'` FBI, `'G'` government, `'L'` law
enforcement or `'C'` criminal. The engine ignores spaces, dashes and
brackets in what the player typed.

| Search | Engine | Records |
|---|---|---|
| Phone | `ING_search_phone` (0x5151A0) | Table at 0x65E0F0 |
| Plate | 0x514DE0 | The NSA car (240EAK, government: "Error: Restricted Data") and Mulder and Scully's rental (621517, civilian) |
| Name | 0x464F70 | 60 records at 0x65E1A0 |

A name record has five fields: a key item, whose media list gives the
databases that hold the person and then the names they answer to, a
record item with the 8 field texts, a mug shot item, a fingerprint item
and the field notes. Finding a person shows their mug shot and
fingerprint, fills the 8 fields (items at 0x65E180) and shows the field
labels (0x65E160). James Wong's record answers only once
`SHANKSN2_bDoneWithWong` is set, which happens when the player leaves
him on the docks. When nothing is found, the ING shows "No Data Found".
After a search the engine runs action list 90694 (found) or 90038 (not
found).

## E-mail

`SendEmail(media)` (0x484690) puts a mail, a text file under
`Text/Emails/`, in the mailbox. The computer's mail screen (layout 15171)
shows 8 rows, oldest at the top, scrolled so the newest is in view
(`DisplayInBox`, 0x48B7A0): the sender on one line, the subject on the
next and an icon while the mail is unread (0x48BE50).
`GetCurrEmail(row, var)` puts the mail of a row in the variable (0 for
an empty row), `MarkEmailRead(row)` marks it read, `EmailDelete(var)`
deletes it and `ScrollHeaders` scrolls the rows.

`InitEmailRead(item, var)` (0x43D9F0) shows a mail. Three mails have an
attachment, and for them the engine shows the items that open it: Amis's
Tarakan prints (61775, item 72722, which opens the fingerprint search),
the coroner's crew prints (64527, item 91007) and mail 61765.
The whole mail, headers included, goes into one scrolling text box
(0x4A3AF0): on the computer item 54950, or the smaller 72758 when the
mail has an attachment. Mail files end their lines with CR LF.

`PlayAssetAt(media, x, y)` (0x491190) plays a small clip over the screen,
such as the ING's progress bar; its start triggers start the search's
timer. `INGDisplayCook` (0x4B6620) shows Cook's ING record (number 3),
or "Restricted Data" once variable 5095 is set.

## Writing mail

The computer's compose screen (layout 38166) and the PDA's (40509) send
mail to nine people (table 0x6584D0): Amis, Cook, Shanks, Skinner, Jim
Seitz, Mike Robinson, Barbara Willmore, Pam Hill and Perry Allen.

- `ForwardObject(type)` encloses what the player was reading: `'M'` the
  Media Index article, `'I'` the ING record, `'N'` the PDA notes page.
- `DisplayAddrs('T')` and `DisplayAddrs('C')` open the To and Cc pickers
  (five rows, scrolled with `ScrollAddrs`); `AddrSelected(row)` checks a
  person; leaving the picker runs `CreateAddrList` and the To or Cc line
  shows the choice. On the PDA, `AddrSelPDA(row)` picks one person.
- `EmailSend` (0x474E20) gives the forward to everyone on both lines,
  once each. Each enclosure has a reply per person (tables 0x65D188,
  0x65E650, 0x658F88), which waits until `EmailFlushMess` runs: the
  story calls it when Willmore leaves certain places.

## Cell phone

The phone (layout 15297) dials with its keypad: `PhoneButton(key,
number, sound)` (0x51F960) adds a digit, 13 at most, shows the number in
Phn.ttr and plays the button's sound. MENU opens the address book
(`PhoneMenuInit`, 0x51F640): the enabled media of item 45309, each a
name and a number on its last line; `PhoneFlipName` steps through it,
and the next digit typed starts a new number. Send runs `PhoneSend` from
a timer (`Phone_lookup`, 0x51FCD0):

- more than 11 digits: the phone rings on (list 67422);
- ten digits outside Seattle's area code 206: a message says to dial 1
  first (list 83305);
- a number in the engine's book: the call's trigger and list go into two
  variables, and the send key's kind 6 triggers place the call
  (`DoActionListID`);
- any other number rings on.

## Photo viewer

The computer's photo screen (layout 15232, 0x4B2370) shows up to 20
thumbnails, five a row, of the photos downloaded from the camera.
`PhotoDownload` (0x4B2C30) takes the camera's new photos at once, with
no screen of its own; the Download button's click sound comes from the
data. The computer keeps 60 photos: past that, message 67505 says
"Maximum number of photos reached" and the rest stay in the camera.
`PhotoEnlarge(slot)` shows one in the top corner (item 51396, 160×120),
where the sedan's plate reads 240 EAK; the thumbnails are 80×60. Both
stretch the part of the frame the photo shows. `PhotoDelete` removes the
enlarged photo. `PhotoScroll` moves a row at a time: down while the
screen shows 20 thumbnails (0x4B2980), up while scrolled (0x4B26E0).
`PhotoForward` is an empty function in the original.

The Video button (70851) stays greyed: the only action that turns it on
belongs to layout 52158, a video capture screen that only the button
itself opens.

## Media Index

The computer's Media Index (layout 15208) searches newspaper articles.
`MSKeyPressed` types into the field and `MediaSearch` (0x4654A0) runs
from the progress clip's timer. Sixteen items (table 0x65D148) each hold
an article and its keywords; the typed words must equal a keyword, case
aside. A match shows the article and turns Forward on; the Tarakan
article also plays a news clip. Anything else shows "No Data Found".

## PDA field notes

The PDA's notepad (layout 32821) shows Willmore's field notes a page at
a time (`NotePadInit`, 0x4CF8E0; `NoteFlipDay`). `EnablePDANote(note)`
records a note. There are 23 pages, each a layout item whose media are
its notes; a page opens once one of its notes is recorded, and the pages
up to the first one with no note can be read. Pages 5 to 8 and 13 and 14
change order with the places visited first (variables 5325, 5328 to
5330).

## PDA address book

The PDA's address book (layout 32823) shows a card at a time
(`PDAInitAddr`, `PDAFlipAddr`, 0x4C9AD0) from the enabled media of item
45307: name, mail address and street address.

## PDA map

The PDA's maps (layouts 34008, 34010 and others) mark each place with an
item that lists two pictures, the green dot and then the red one; both
are enabled, and an item draws its enabled pictures in order, so an open
place shows red. A place's hotspot, over its dot, is enabled when the
story opens the place: pointing at it shows the place's NSEW ring and its
name (kind 4 triggers), a click travels there. A closed place's hotspot
is disabled, so a click there falls through to the map's "back up" area. The PDA's
pictures (`pda pieces` in their names) have a white background where
the game's other pictures have blue: our engine keys out white in them.

## Books

Willmore's journal on his nightstand (layout 45360, `JournalInit`,
`JournalFlip`, 0x4A4C40) and Scully's Bible at the Comity Inn (layout
60518, `BibleInit`, `BibleFlip`, 0x507540) show two pages side by side.
The journal's pages are the enabled media of item 49422, so it grows as
the story goes on, and it opens at the last entries.

Other documents are close-ups with pages, one layout per page (the lab's
translation of the Russian log: layouts 45476 .. 45484, and others from
45476 to 90942): a strip at each edge of the page turns to the next or
the previous page (cursors 284 and 285), the page's halves zoom in
(cursor 7164), and `PageTurnSound` plays. These items lie over the
close-up's full-screen "back up" item (cursor 287): the smaller item
takes the pointer.

## Secret base terminal

A terminal in the secret base (layout 52692) lists files; each asks for
a password (layout 53263). `SBaseKeyPress` shows a mark per letter typed
and OK always leads to the refusal (layout 53268).

## Options

The main menu's Options item opens layout 49738, with three tabs
(Audio, Graphics, Game Play). Each setting is a GAM variable
(`Pref_...`): yes or no settings toggle, lettered ones cycle (difficulty
S, H, E), volumes go from 0 to 100. The engine keeps them apart from the
game, so they outlive a new game or a load; we save them in the file
`prefs` in the save folder.

| Setting | Effect |
|---|---|
| Artificial Intuition | The hint icon shows only when on (on unless turned off) |
| Action Scene Auto-Rewind | A death asks Try again only when on |
| Action Scene Difficulty | The goons' chance to fire first |
| Closed Captioning | Subtitles under the clips (off at first) |
| Inventory | `V` keeps the inventory bar up |
| Rollover Text | Names under icons and inventory items |
| Skip Introduction | No opening titles |
| Right/Command + Click to Skip Video Clip | Clips skip only with right click or Command click, and only when on |
| Volumes | Dialogue (clips) and effects (sounds), times the game volume |
| Subliminal Messages | Words flash over the game (see [Subliminal messages](#subliminal-messages)) |
| Flashlight Beam | `M`edium, `W`ide, `S`mall: the size of the lit circle in the dark |

The lettered settings cycle in the exe's order: the beam `M`, `W`, `S`
(0x65CFF8) and the brightness `M`, `B`right, `D`im (0x65CFF4).

The two presets of the first run's Game Configuration box (`PrefDefaults`,
0x4C1830 and 0x4C1700) set the same group of settings. Best Quality sets
the beam to Wide and turns on transitions, translucency, smooth text,
subliminal messages, high quality video, live environments, 3D sound and
rollover text. Best Performance sets the beam to Small, turns those off
(not rollover text), and turns closed captioning off. Neither touches the
flashlight's brightness.

In this exe only the registry code (0x500xxx) reads Transitions,
Translucency, 3D Sound, High Quality Video and Live Environments; no
other engine code does. Scripts can read them through their GAM
variables, which our engine fills. The flashlight's brightness picks one
of five darkness levels with the scene's own light (the third argument
of `SetFLightProps`, 0x49EA10); our engine keeps one level for now.

The Graphics tab (layout 49783) has a Closed Captioning row: button
49939 runs `PrefClosedCap`, and lights 49889 (off) and 49891 (on) show
the setting. The tab's background lies in front of the row and has no
label for it, so the shipped game never shows it. Our engine draws the
button's light over the background, with a "Closed Captioning" label.

## Story progress

Each part of the story (a node) ends when the engine says so.
`SetIsNode2Done` .. `SetIsNode6Done` (0x4BC370 ..) check the variables
that `RegNodeNVars` registered and set the last one:

| Node | Complete when |
|---|---|
| 2 | Cook's talk at the desk is over and 3 pieces of evidence went to the lab |
| 3 | The coroner's office is done, Cook's field office scene too, and 3 pieces of evidence were processed (2 without the translated Cyrillic document) |
| 4, 6 | The node's last scene is finished |
| 5 | The hauling yard and the coroner's office are done |

The links between nodes have their own checks: `SetIsLink2Done` and
`SetIsLink3Done` (0x4BC330, 0x4BC350) set the second variable of
`RegLink2Vars` or `RegLink3Vars` when the current node is 12 or 13 and
the first variable is set. `RandGen(var, n)` gives the variable a random
value from 0 to n, and `RandGenRange(var, lo, hi)` one from lo to hi.

Sounds run their end triggers too: the alarm clock's end plays the
morning and shows the location card. A sound under `Loops/` never ends.

The travel lists then move `iCurrNode` to the link that follows: node
2 complete makes it 11, the warehouse at night. `SwapDisc`'s last
argument is this node variable, not a disc number.

## Gunfights

A gunfight clip has a HOT file (see [HOT](../formats/hot.md)) with a
rectangle that follows the target. A click inside the rectangle while it
is active is a shot. The engine maps the rectangle ID to a shot number
(0x4F4510); most shots need the gun in hand. Each shot plays a fixed clip
(0x4F4AC0). After the clip, depending on the shot, the game goes to a fixed
view, starts the current view again (a miss), or lets the clip's own end
triggers go on.

The Smolnikoff warehouse fight in node 6 has three areas with three goon
clips each:

1. `InitSmShootout(var, var, var)` resets the fight. Each variable is set
   when its area is clear.
2. `DoSmolShootout` goes to a random area that is not clear yet, and to
   that area's next clip. When all three areas are clear, it goes to the
   first floor (view 5208).
3. A goon clip starts timers 10 and 11. Timer 11 calls `SmIsWillShot1`:
   the goon may fire first. The chance depends on the try and on the
   difficulty (var 991): 20, 40 or 60 percent on the first try, and 50,
   65 or 80 percent on later tries. On a hit, Willmore's death clip plays.
   Timer 10 plays a random second chance or the next round.
4. The clip of a goon who is shot calls `SmolGoonShot1` when it starts,
   which clears the area, and `DoSmolShootout` when it ends.

Two fights in Alaska each have two NSA agents, and the engine counts who
is still standing:

- On Rauch's porch, the "gunfight" action icon (24616) starts the fight.
  Rectangles 101 and 103 are one agent (shot 1), 102 and 104 the other
  (shot 2). The counter is 0x4F5720. Each hit starts the view again until
  both agents are down. Then the engine puts `'a'` in RegViewState and
  goes to the porch (view 8138, through 0x4F3C60). The view's leave
  triggers read the `'a'`, and the NSA car takes Willmore to the secret
  base.
- In the woods, shots 4 and 5 are the two agents (counter 0x4F5A80).
  With both down, clip Sc114L (38448) plays.

Many dialogue clips also have rectangles 500 and 600 over the people on
screen. With the gun in hand, rectangle 600 (shot 28) ends the game in
prison (clip 19656). Rectangle 500 (shot 27) is suicide: the engine puts
`'S'` in RegViewState and opens one of two note screens (layouts 62847
and 62849). `SuicideNote` (0x4BCA40) writes one of three notes on it,
in ZonkersHand, the face of `Jrn.ttr`, at 14 points, black. Willmore's
journal (item 49422) uses the same font (0x4A4BA0, 0x4A4E70). A click
on the note ends the game.

Play scripts use `shoot [id]`: a shot at that rectangle of the view's
clip, or at the clip's first rectangle.

## Subliminal messages

The Options screen's Subliminal Messages (`Pref_bSubliminalMessages`,
variable 985, off by default) flashes words from `xfiless.dll` over the
game. The engine's second text object (app +0x108, vtable `0x65DE88`,
whose DLL slot names `XFilesS.dll`) runs while the preference is on
(`0x4E4FD0`). Every 6000 ms (slot 4, `0x443BB0`) its slot 9
(`0x4681D0`) draws a number from 1 to 4; unless it is 4, the object
shows a word for 0 ms (slot 5, `0x45BA30`), so for a single frame. The
word is in Courier New 20 (`Font_select(4, 20)`), dark grey (50, 50,
50: the preferences' byte at +0xC8), centred in the rectangle at
`0x6C48A0`, which is the whole screen. `TextOn(0)` hides it with the
other engine texts.

Our engine picks the word at random from the whole table, as far as the
draw is read; the exe's choice of string is not traced further.

## Artificial Intuition

The AI icon (evidence icon 56185) sits in the top-right corner, under
the main menu icon; the Help screen shows it there. It has no still
picture: its rollover list names `AI.pff` (56700), eight frames of a
spinning disc. Our engine shows it, spinning, only while a hint is
there for the player: `SetAIGlow` is on, or one of the hint list's
conditions holds. A hint list stays set most of the game, so showing
it whenever a list is set would keep the icon up all the time. `SetAIList(trigger, list)` (0x460170) sets the hint: a click on
the icon runs the action list with the trigger's parameters, which often
shows an action icon ("climb the railroad pole"). The engine makes the
icon glow while one of the list's conditions holds (0x4FE820).
`ClearAIList` removes the hint; travelling clears it.

## Binoculars

Taking the binoculars in hand (`OnBinocClick`, 0x518C80) shows the
close-up of the view at once, when it has one: a view of the same
viewpoint that no move leads to, named after the compass direction
("S number cu" beside the south view). Its picture shows whatever its
enable state, and its triggers run as usual. Putting the binoculars away
returns to the view.

## Characters that walk Willmore

`CharTeleport(event, event, node, location, viewpoint, view)` (0x4B58E0)
moves Willmore to a view, with the node, location and viewpoint changes
in between. A character uses it when clicked: Cook in the hall walks
Willmore to the meeting room. `DisplayDBox(character view)` (0x47CF00)
opens a character's dialogue box after a scene; `DisplayDBox(0)` closes
it.

## Side scenes

- `GetPlayFBIShot`, `GetPlayBones` and `GetPlayCancer` (0x4B0B30 and on)
  read 1 the first time a session and 0 after: some clips play once.
- `PrepBombTime(timer, media)` (0x4D0F80) starts the bomb's three-minute
  countdown clip where the timer is. Clips play only the time range their
  media entry names (for example `XV/90178.xmv 59100..60767`).
- `SmGoonShoots(result, try, view)` (0x4B0460): on Smolnikoff's stairs a
  goon may fire first, 20, 40 or 60 percent on the second try and 50, 65
  or 80 on the third, by difficulty.
- `DrawGunRauch(state, letter)` (0x4B0410): drawing the gun while the NSA
  agents talk on Rauch's porch starts the gunfight (view 39746).
- `SetShanksVar(flag)` (0x51E160) works out what Shanks has to report
  from the variables `RegShanksNode2`, `3` and `6` registered; in node 2
  it also mails Willmore about the warehouse.
- `SuicideNote` and shot 27: see [Gunfights](#gunfights).

## The end of the game

`EndGame(var)` (0x4B6020) ends the game: death, or the credits after the
last scene. Nothing runs after it. When the variable is set (a death) and
`SaveGameState` has taken a checkpoint, the engine asks "Try again?"
(engine string 39). Yes goes back to the checkpoint; otherwise the game
returns to the main menu.

## Alt shortcuts

The window procedure (0x43ECD0) sends `WM_SYSKEYDOWN`, a key pressed
with Alt, to `app_on_key` (0x46BAC0), which runs `app_key_shortcuts`
(0x46BAE0) with a byte table at 0x46C040. Any player can use them; a
held key repeats. Only the AI icon shows a change at once. Our engine
takes Alt (Option on a Mac) the same way.

| Key | What it does |
|---|---|
| Alt+`0` to Alt+`9` | The game volume (`Pref_iVolumeGame`, 979): the digit times 11, then every live sound takes it (0x469850) |
| Alt+`A` | Toggles Artificial Intuition (873) |
| Alt+`M` | Toggles Subliminal Messages (985) |
| Alt+`R` | Toggles Rollover Text (982) |
| Alt+`T` | Toggles Transitions (986) |
| Alt+`V` | Toggles High Quality Video (4210) |
| Alt+`P` | Pauses or resumes the game's clips, sounds and timers (0x4E02B0) |
| Alt+`X` | Quits, as the main menu's Quit (0x42A680 mode 4), with the save-on-exit question |
| Alt+`S` | 0x42A680 mode 0: a save without the save-on-exit question; not traced further, not in our engine |
| Alt+`L` | Calls an empty function (0x4AF640) |
| Shift+Alt+`F`, `H`, `I`, `J` | Developer switches: a display list flag, a display object, a message box with the node and uber variables, stopping the credits. Not in our engine |

## Keyboard and d-pad

The original plays with the mouse only. Our engine adds keys that move
the pointer: the arrow keys (the Vita's d-pad) go to the nearest thing
that takes a click in that direction, Tab and Shift+Tab (R and L) to the
next and previous one, and Enter or Space (Cross, Square) click. The
targets are the menu rows, the message box buttons, the buttons of the
layout on top, the dialogue box's questions, the emotion and action
icons, the view's hotspots, the inventory once it shows (I or Triangle
brings it up) and the AI icon. While a text field has the focus (the
computer's login, the ING), Tab and Enter go to the field.

In a view the plain arrow keys take the view's exits at once. A
gamepad's d-pad (the Vita's, and on Android a gamepad's or a hat's)
arrives as Ctrl+arrows instead, so it only moves the pointer and only a
click button enters a place: pressing Up to reach a hotspot no longer
walks into a close-up.

The pointer goes to the centre of a target when a click there lands on
it. Hotspots overlap (see below), and of a layout's items the smallest
wins: when the centre belongs to another, the pointer goes to the
nearest point that does not, and a target that has no such point is
skipped, as a mouse could not click it either. In the database 177 of
the 4,442 hotspots of the 1,657 views have their centre taken by another;
52 of them are skipped, mostly a move under another move with the same
rectangle, of which the game enables one.

From the scene, the inventory and the AI icon come after the scene's own
targets: the arrows go to them only when nothing of the scene lies in
that direction, and the first Tab goes to the nearest thing in the scene.

### Which hotspot takes a click

The display keeps the objects on screen in one list per layer, in the
order they were added (`0x433180`, at the end of the list). A view adds
its characters (layer 6), its moves (layer 5) and its explorables (layer
20), each in the order of its list in the database. The hit test
(`0x4E0ED0`) tries, in the picture area, the characters, then the
explorables, then the moves, and takes the first of a list that holds the
point. So an explorable over a move blocks it whatever their sizes, and a
close-up listed before the way back takes its clicks though the way back
fills the picture (views 7306, the bullet in the warehouse, and 26092).

An object enabled while the view is up goes to the end of its list in the
original. Our engine keeps the database order.

## The main menu during a game

Two ways open the main menu during a game, also while a clip plays:

- Escape;
- the main menu icon, the spinning blue X (`VCCursor` 25541). The Help
  screen shows it in the top-right corner, above the Artificial
  Intuition icon. Our engine shows it when the pointer comes to that
  corner, as the inventory appears at the bottom, and a click on it
  opens the menu.

The game holds behind the menu: the clip, its sound, the ambient sound
and the location card stop where they are, and the game clock stops.
They also hold on the Options, Help, Save and Load screens opened from
the menu. They go on from the same place when the player returns.

### The Help screen

The Help screen is layout 50460, a picture of the game screen. When it
opens, its actions put one `ScrollTextList` text on each of its text
items (51090 to 51108, and 80255 for the Artificial Intuition icon).
Each text item starts switched off. Hovering a part of the picture (an
area item such as 50495, the emotion icons) switches on that part's
highlight (50472) and its text item (51104), and runs `FadeBack(1)`.
`FadeBack` dims the screen behind the layout's front items, the ones
with a draw order below 0xC8: the Help screen's picture of the game
(0xC8) dims under its highlights and texts (0x65 and up). The PDA calls
`FadeBack(1)` as it opens (item 69888); its map (order 0xC7) stays
bright. Leaving the part switches them off again
and runs `FadeBack(0)`.

Our engine keeps one text per item, removes an item's text when its
layout closes, and draws a text only while its item is switched on.
The last `ScrollTextList` is the one `MainScroll` scrolls.

During a game the menu shows `return.pic` (72895) over the Previous
row: `MainMenu_load_media` adds it at (472, 215)-(640, 273) when
`g_game_in_progress` is set. That row then returns to the game. The
rows (`MainMenu_hover`, `0x45E320`) are 36 pixels high from x 472:
Previous at y 225, Options 275, Help 330, Quit 385.

## Saving and loading

The menu's Save and Load items open the Save screen (layout 82537) and
the Load screen (82634), each with three slots. On the Save screen the
player clicks a slot and types its name. Previous, outside a game, loads
the slot that was saved or loaded last. See [../formats/save.md](../formats/save.md)
for the functions and the file format.

Our saves go to the platform's save folder (`plat_save_dir`), or to
`XF_SAVE_DIR` when it is set:

| Platform | Folder |
|---|---|
| macOS | `~/Library/Application Support/The X-Files` |
| Linux | `$XDG_DATA_HOME/the-x-files` (by default `~/.local/share/the-x-files`) |
| Windows | `%APPDATA%\The X-Files`, or `The X-Files` beside the game on Windows 95 |
| PS Vita | `ux0:data/xfiles/saves` |
| DOS | `SAVES` beside the game |

Quitting with a game going (the menu's Quit, Alt+X) first reads the
Options setting `Pref_bSaveGameOnExit` (var 993, 0x47A950). `A`, the
shipped value, asks string 12, "Do you want to save your current game?":
Yes saves, then quits, and No quits. `Y` saves without asking, and `N`
quits at once. The exe saves to the current game's file; ours saves to
the slot saved or loaded last. With no such slot, the Save screen opens,
and the game quits once a slot is saved.

The engine's questions (no slot name, overwrite a slot, try again) come
from `xfilese.dll`. They show in the engine's own dialog box (0x507E00),
not a Windows message box. The box is the looping clip
`systemBOXmovie.mov` (54200, 340×140), centred on the screen at
(150, 170). The text is Courier New 15, black, in a 315×85 area at
(12, 37) inside the box, with a question mark added to a question. It
is drawn like all the engine's text (0x4050C0): DrawText with
`DT_WORDBREAK | DT_NOPREFIX` and an alignment, here `DT_CENTER`, so the
lines are centred, the first one at the top of the area, each a font's
height (17 pixels) below the last. The
buttons are 72×26 pictures at y 95 inside the box: OK (`SysOk`, 72702)
at x 134, or Yes (`SysYes`, 72700) at x 88 and No (`SysNo`, 72698) at
x 180. Three-button boxes put them at 42, 134 and 226; the game does
not use them.

The isolation chamber in the secret base reports its doors and power
through `IsoChamberStat(door A, door B, power, eight outputs)` (0x4B6850),
which sets one output for each combination.

## Fades

`FadeToBlack(event)` (0x4B6140) fades the screen to black over 2
seconds; the explorer keeps it black until the view changes.

`AlienBlast` (0x4B5780 → 0x50C6B0) runs as the alien's blast sound
(Blast.amv) starts in the secret base, before the game-over clip. It
drops moves already queued, ends the view's moves and objects so the
view takes no more clicks, and fades the screen to white with the
routine `FadeToBlack` uses (0x4A89A0, colour 0); the white stays until
a view is built again. Our fade lasts 2 seconds, as for `FadeToBlack`;
the original's constants (500 and 1000 ms) are not mapped to a time yet.
`FadeBack(on)` (0x48A2B0) shows or hides a set of screen layers through
0x40BC30; the explorer dims the screen behind the Help screen's parts.

## Debug overlay

Ctrl+Shift+D (or `XF_DEBUG_OVERLAY=1`) shows the hotspot outlines (green
for moves, yellow for objects, cyan for characters) and the name of the
view's media. It is off by default.

## Not yet like the original

- The camera's photos-left count uses bold Arial for the Windows System
  font.
- The rectangle of a photo in an original `.x` save is used as it is,
  as a part of the media's frame in its pixels; that is not checked
  against the original yet.
- The position of the inventory bar comes from the help texts, not
  from the engine code.

## Episode 3X99

An addition of this engine, not in the original: the main menu has an
extra row under Quit, **Episode 3X99**. It plays the whole story by
itself, from a new game to the credits, so the game can be watched like
an episode of the series.

The episode follows the story scripts in `tests/play` (`disc1.txt` to
`disc7.txt`), the path that completes the game. The program carries
their steps, built by `tools/episode/make_episode.py` into
`src/games/xfiles/episode.c`. As it plays:

- every clip plays to its end, with a moment after it to see the scene;
- the pointer moves to each thing before it is clicked: a hotspot, a
  question in the dialogue box, an inventory item, an icon;
- in a gunfight, it aims at the target and fires while the target is up;
- the player's input is ignored, except Escape (Start on the Vita),
  which stops the episode and opens the menu.

The random chances start as in the scripts, so the gunfights go the
way the scripts expect. The steps use the object IDs of the English
game; a release whose IDs differ stops at the first step that does not
match and goes back to the menu.
