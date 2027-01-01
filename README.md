# NeoDial

Replacement firmware for the [Fosi DAP Neo](https://fosiaudio.com), built around its wheel. A pointer stays still and the content moves under it, one step per click. Turning only looks; pressing OK acts.

This is austinsomer's fork of [BasilSkyWalk/NeoDial](https://github.com/BasilSkyWalk/NeoDial), with its own features and [its own releases](https://github.com/austinsomer/NeoDial/releases). [What's new and what's next](CHANGELOG.md).

It has a companion desktop app for Linux, [Crate](#crate-the-companion-app), for music, playlists and updates.

<table>
  <tr>
    <td align="center"><img src="docs/images/home.gif" width="200" alt="Home: turning the dial of sources"><br>Home</td>
    <td align="center"><img src="docs/images/now-playing.gif" width="200" alt="Now Playing: the dial of controls rising over the cover"><br>Now Playing</td>
    <td align="center"><img src="docs/images/spectrum.gif" width="200" alt="Now Playing with the live spectrum"><br>Live spectrum</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/radio.gif" width="200" alt="Radio: tuning between stations through static"><br>Radio</td>
    <td align="center"><img src="docs/images/equalizer.gif" width="200" alt="Equalizer: presets, files and seven bands"><br>Equalizer</td>
    <td align="center"><img src="docs/images/themes.gif" width="200" alt="Themes: each one shows as the wheel turns"><br>Themes</td>
  </tr>
</table>

Recorded in the simulator with an invented library.

NeoDial is unofficial: it isn't made, endorsed or supported by Fosi Audio. Fosi Audio and DAP Neo are trademarks of their owner. Installing it is at your own risk; read [Going back to the stock firmware](docs/going-back-to-stock.md) first.

## What it does

- **Home** is a dial of sources, each with a live readout: Library, Playlists, Playing, Radio, Books, Podcasts, Utilities and Settings.
- **Library** lists songs, artists, album artists, albums, genres, playlists and folders, with fast A–Z jumps. You can make and change playlists on the player.
- **Now Playing** shows the cover or a live spectrum. Turn the wheel and a dial of controls rises: play/pause, position, queue, shuffle/repeat and favourite.
- **Radio** turns your own music into stations that play on a schedule. You tune between them through static.
- **Books and Podcasts** come from `Audiobooks` and `Podcasts` folders and remember where you stopped. Holding a volume button jumps 30 seconds ahead or 15 seconds back.
- **Equalizer**: presets, seven bands you set yourself, and correction files for your headphones, for example from [AutoEq](https://github.com/jaakkopasanen/AutoEq).
- **Bluetooth** headphones, with their own play and pause buttons. Music can go on by itself when they reconnect.
- **Utilities**: an alarm that wakes you with a tone or music, sleep sounds and a sleep timer.
- **USB DAC** makes the Neo a sound card for a computer or phone, with the wheel as its volume knob.
- **[Themes](docs/themes.md)**: eleven, with a lock screen that shows the cover or the spectrum.
- Volume levelling, a clock, and battery and charging displays.
- It plays FLAC, ALAC, MP3, AAC, Opus, Ogg Vorbis, QOA and WAV.

## Installing

1. **Back up your stock firmware first** ([how](docs/going-back-to-stock.md)).
2. Download `DP3_Vnnn.IMG` from the [latest release](https://github.com/austinsomer/NeoDial/releases/latest).
3. Connect the Neo over USB and copy the file to the top level of its internal storage (not the microSD card).
4. Eject, unplug, and switch the Neo off and on. The stock firmware installs it and NeoDial starts.

To update, copy the new file the same way while NeoDial runs, then eject and unplug. NeoDial installs it and restarts. It waits if the battery is under 20%.

These releases hold only NeoDial. Fosi Audio's official stock firmware, for recovering a player that won't start, is with the [original project's releases](https://github.com/BasilSkyWalk/NeoDial/releases).

On Linux, [Crate](#crate-the-companion-app) can do these updates for you.

The [user guide](docs/user-guide.md) covers the controls and everything else.

## Crate, the companion app

[Crate](https://github.com/austinsomer/crate) is a desktop app for Linux that looks after a Neo running NeoDial.

![Crate: the albums of a home library, with those on the player marked](docs/images/crate.png)

With it you can:

- Browse and play your home music library, from Plex or a folder, and copy what you pick to the player.
- Edit tags and covers, and make playlists and smart playlists.
- Keep your place in audiobooks in step with Audiobookshelf.
- Install new NeoDial releases when the player is connected.

NeoDial works without it: you can copy music and updates to the player by hand.

## Built on EchoPod

NeoDial is an interface on top of the [EchoPod](https://github.com/BasilSkyWalk/echopod) engine, the open firmware for the FiiO Echo Mini. The engine does the playback, decoding, library, Bluetooth and the Neo's hardware. It lives in `engine/`.

## Building

Simulator and tests:

```
cmake --preset neo-sim
cmake --build --preset neo-sim
ctest --preset neo-sim
build/neo-sim/engine/platform/sim/echo_sim
```

In the simulator, the mouse wheel or arrow keys turn the wheel, Enter is OK, +/− is volume and P is power.

Neo firmware (needs `arm-none-eabi-gcc`):

```
cmake --preset neo
cmake --build --preset neo
```

This writes `build/neo/DP3_Vnnn.IMG` and `neo_slot.bin`, the same firmware as a slot image for recovery mode.

[CONTRIBUTING.md](docs/CONTRIBUTING.md) has the code rules, how engine changes land and how versions are numbered. [SPEC.md](docs/SPEC.md) is the product spec.

## Licence

GPL-3.0-or-later, like the engine. The Inter font is under the SIL Open Font License 1.1 (`engine/assets/fonts/inter/OFL.txt`).
