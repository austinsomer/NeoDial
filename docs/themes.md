# Themes in this build

This build of NeoDial adds a theme list, a Hi-fi theme with a live spectrum, and the B612 font.

## Choosing a theme

Open Settings, then Display, and press OK on **Theme**. Each row shows its theme's background with the text, accent and selection colours on it; Auto shows its light and dark halves. Turning the wheel shows each theme straight away. OK keeps it. Holding OK goes back and keeps the old one.

Themes: Paper, Ink, Auto, Hi-fi, Omarchy, Smoke, Click wheel, Dusk, Pocket radio, Mixtape and One bit. Hi-fi is the default. A preference file saved by an earlier NeoDial keeps its theme.

## Adding a theme

Add an entry to `PaletteKind` just before `PALETTE_COUNT` (never in the middle: the number is saved), then its colours and name in `src/neodial/palette.c`. `tests/test_palette.c` checks that every theme's text has enough contrast. A theme with a `meter` colour starts with the spectrum in place of the cover.

## Cover or spectrum

The two screens have separate settings, and both work with every theme.

- **Now Playing**: turn the wheel to the three bars and press OK to switch. The same choice is in Settings, Display, **Playing view**: From theme (default), Cover or Spectrum.
- **Lock screen**: Settings, Display, **Lock screen**: Cover (default), Spectrum or Off. It appears when the screen is turned on while a song is loaded. Turning the wheel leaves it.

## The spectrum

`hal_audio_listen()` copies a few samples from the buffer the sound chip is about to play. It only reads. `src/neodial/meter.c` measures 24 bands from 60 Hz to 15 kHz, 25 times a second, at 3 dB a row.

If the player has less than a quarter of its sound buffer to spare, the spectrum waits, so that decoding always comes first. It runs only while it is on show, with the screen on.

`tools/build_meter.py` works out the band table.

## The font

B612 was drawn for aircraft displays and is under the SIL Open Font License (`engine/assets/fonts/b612/OFL.txt`). Accented letters and other scripts still use Inter and Noto.
