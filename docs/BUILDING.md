# Building

The engine is plain C99 with no third-party libraries. Each platform
backend uses only the APIs of that operating system.

## macOS

You need the Xcode command line tools (`xcode-select --install`).

```sh
make            # optimized build with debug symbols
make DEBUG=1    # no optimization, AddressSanitizer and UBSan
```

The build writes two programs to `build/`:

| Program | Purpose |
|---|---|
| `build/xfiles` | The game. |
| `build/xftool` | A command-line tool that lists, checks and extracts game files. |

## Linux, Steam Deck and Steam Machine

You need a C compiler, `make` and the X11 and ALSA headers (on Debian or
Ubuntu: `sudo apt install build-essential libx11-dev libasound2-dev`).

```sh
make
```

The backend (`src/platform/linux`) opens an X11 window, which also runs
under Wayland through XWayland, and plays sound through ALSA. On a Steam
Deck or a Steam Machine, add `build/xfiles` to Steam as a non-Steam
game.

Gamepads are read from the kernel's `/dev/input/event*` nodes, with no
library (`pads.c`): every device with a stick and a lower face button,
all of them as one, also when plugged in later. The buttons are in the
[README](../README.md#running-a-release). On the Deck, Steam makes a
virtual X-Box 360 pad for a game started from Steam whose controller
layout is a **Gamepad** one; with a keyboard and mouse layout, or outside
Steam, the Deck's controls arrive as keys and a mouse instead. The log
names each pad found.

## Windows

Cross-build from macOS or Linux with MinGW-w64:

```sh
make PLATFORM=windows CC=x86_64-w64-mingw32-gcc
```

The backend (`src/platform/windows`) draws with GDI and plays sound with
`waveOut`, using only calls that Windows 95 already had.

## Windows 9x and DOS

Both build with Open Watcom 2.0 (`export WATCOM=<install>` with its
`binl64` or `bino64` folder on `PATH`):

```sh
make win9x   # build/win9x/XFILES.EXE, the Win32 backend
make dos     # build/dos/XFILES.EXE and XFTOOL.EXE, DOS/4GW programs
```

The DOS program needs `DOS4GW.EXE` from Open Watcom beside it, VESA 2.0
with a 640x480 mode at 32, 16 or 15 bits per pixel and a linear
framebuffer, and a mouse driver. For sound it reads the Sound Blaster
settings from the `BLASTER` variable. Under DOS, run it with the game
folder: `XFILES --explore C:\XFILES 0 1`.

## PlayStation Vita

```sh
docker run --rm -v "$PWD:/src" -w /src vitasdk/vitasdk make vita
```

This builds `build/vita/xfiles.vpk` with VitaSDK. Copy the game files to
`ux0:data/xfiles`. The front touch panel is the pointer (a short tap
clicks, sliding only points); either stick
moves it, Cross and Circle are the mouse buttons and Start is Escape.
Clicking a text field, such as a login, opens the system keyboard; its
text replaces the field's. The Vita waits for the vertical blank, so frames never tear.
The Vita has no Courier New: copy `cour.ttf` into the game folder for
the location captions.

## Android

```sh
make android                   # build/android/xfiles.apk
make android-install           # build it and install it with adb
make android-data GAME_DIR=data ANDROID_LANGS="en pt"
make android-run               # start it and show its log
```

This builds an APK for arm64-v8a, armeabi-v7a and x86_64 with the
Android SDK's command-line tools only: the NDK, CMake, `aapt2`, `d8` and
`apksigner`, with no Gradle. `javac` (JDK 11 or later) compiles the Java
classes: the launcher, and the game's activity, which gives the on-screen
keyboard a view to type into. It needs Android 8.0 or later. Set `ANDROID_HOME` if the SDK is not in `~/Library/Android/sdk`,
and `ABIS=arm64-v8a` to build only one. Without a release key
(`ANDROID_KEYSTORE`, `ANDROID_KEYSTORE_PASS`, `ANDROID_KEY_ALIAS`) it is
signed with the usual debug key, `~/.android/debug.keystore` (made there
if it is missing). An APK signed with one key cannot update an install
signed with another: uninstalling first also deletes the game data in
`Android/data/`. With more than one
device connected, `ADB_SERIAL=<serial>` picks one.

The app opens on a launcher that lists the games it finds and adds more:

- **Choose a folder** looks for games in a folder and two levels below
  it, on the internal storage or an SD card. A game can then be played
  from there, with nothing copied, or copied into the app's folder on the
  internal storage or on the card. Playing from there needs a permission,
  because the engine reads files by path: "all files access" since
  Android 11, storage access before. Copying needs none. Android does not
  let you choose the top of a card or the Download folder.
- **Import a zip** copies the games in a zip.

The app's folder is `Android/data/io.github.xesf.xfiles/files/` on each
storage. Every folder in it that holds a game is listed, so a game copied
there by hand works too. It is laid out like the `game` folder of the
desktop builds: the files of one release, or one folder per language.
`android-data` copies the language folders named in `ANDROID_LANGS` to
`files/game/` on the internal storage. To put them on a card, add
`ANDROID_GAME=/storage/<card>/Games/X-Files` (`adb shell ls /storage`
shows the card's name) and choose that folder in the launcher: Android 11
does not let `adb` write to an app's folder on a card. A language folder
without `XFILES.HDB` and `XFILES.GAM` needs them from another CD release:
the CD releases share one database.

The saves go in `files/saves/` on the internal storage, wherever the game
is. Uninstalling the app deletes its folders, with the saves and the games
copied there, but not a game played from a folder of your own.

The app itself can only go on a card that Android has formatted as
internal storage; move it there in the app's settings, under Storage. On
an ordinary card, only the games can go. The app is small, so that is
where the space is.

The touch screen is the pointer: a short tap clicks, and sliding only
points. On a gamepad or a handheld, either stick moves the pointer, A
clicks, B right-clicks, Start and Back are Escape, and Select is F1. The
d-pad moves between the things that take a click (it never takes an
exit by itself), X clicks too, Y shows
the inventory, and L1 and R1 step to the previous and next one. A mouse
and a keyboard work as on a PC. Clicking a text field with no keyboard
attached opens the on-screen one: what is typed goes into the field as
key presses, the action key is Enter, and the keyboard closes when the
field loses the focus or its screen closes. Back closes it too. The frame keeps its proportions,
centred, and the system scales it to the screen. In the background the
game stops, its sound and clock included. Without `cour.ttf` in the game
folder, the location captions use the system's Cutive Mono. The log is
in `adb logcat -s xfiles`.

## Game data

The engine does not ship any game files. You need your own copy of
*The X-Files Game*. File names are matched without regard to case, so an
install with upper-case names (`XFILES.HDB`) and one with lower-case names
(`xfiles.hdb`) both work.

## Release packages

```sh
make dist                 # build/dist/xfiles-<version>-macos.zip
make dist VERSION=v0.1.0  # with an explicit version
```

`make dist` builds the engine for Apple silicon and Intel, merges the two
with `lipo`, and packs `X-Files.app`, `xftool`, `README.md` and `LICENSE`.
It never packs game files. Pushing a tag that starts with `v` makes the
`release` workflow build the same zip and publish it as a GitHub release. It
builds the other platforms' packages too, the Android APK included. The
APK is signed with the release key in the repository secrets
`ANDROID_KEYSTORE_BASE64` (the keystore file in base64),
`ANDROID_KEYSTORE_PASS` and `ANDROID_KEY_ALIAS`; without them it gets a
throwaway debug key, and it cannot update an earlier install.
The `build` workflow builds and runs the unit tests on every push.

Without arguments, the app looks for the game in `$XF_GAME_DIR`, then in
a folder named `game` beside the program or beside `X-Files.app`, then in
`./game`. `XF_MEDIA_DIR` names one more folder of clips.

